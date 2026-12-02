#include "Runner.h"
#include "../Manager/ManagerModel.h"
#include "../Utility/Log.h"
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace Automation {
void ModelTarget::open(const std::string& form, const Forms::Params& params) { model_.leaving(model_.screen()); model_.setScreen(form, params); }
void ModelTarget::set(const std::string& k, const std::string& v) { model_.set(k, v); }
std::string ModelTarget::get(const std::string& k) { return model_.get(k); }
Forms::Rows ModelTarget::rows(const std::string& k, size_t n) { return model_.rows(k, n); }
std::string ModelTarget::actionProblem(const std::string& a) { return model_.actionProblem(a); }
Forms::Model::Result ModelTarget::runAction(const std::string& a) { return model_.runAction(a); }
bool ModelTarget::backgroundWork() const { return model_.backgroundWork(); }
namespace {
size_t countSteps(const std::vector<Step>& steps) { size_t n = steps.size(); for (const auto& s : steps) n += countSteps(s.body); return n; }
}
Runner::Runner(Target& t, const Recipe& recipe, const std::string& path, const std::string& root, const std::string& report, Clock::duration delay)
    : target_(t), recipe_(recipe), report_(report, std::ios::out | std::ios::trunc), name_(std::filesystem::path(path).filename().string()), delay_(delay), count_(countSteps(recipe.steps)) {
    stack_.push_back({&recipe_.steps, 0, {}, 0, false});
    std::time_t now = std::time(nullptr);
    report_ << "Recipe: " << path << "\nRoot: " << root << "\nStart: " << std::put_time(std::localtime(&now), "%Y-%m-%d %H:%M:%S") << '\n';
    std::ifstream build(std::filesystem::path(root) / "BUILD.txt"); std::string line; if (std::getline(build, line)) report_ << "Build: " << line << '\n';
    report_.flush();
    if (!recipe.errors.empty() || !report_) { status_ = Status::Failed; }
}
void Runner::finish(const std::string& line) {
    if (!section_.empty()) report_ << "Section " << section_ << ": " << sectionSteps_ << " steps, " << sectionFailures_ << " failed\n";
    report_ << line << '\n' << std::flush;
    LOG_NOTICE("Automation", line);
}
void Runner::stop() { if (status_ == Status::Running || status_ == Status::Waiting) { status_ = Status::Stopped; finish("Stopped"); } }
Status Runner::advance(Clock::time_point now) {
    if (status_ == Status::Finished || status_ == Status::Failed || status_ == Status::Stopped) return status_;
    if (!timing_ && now < next_) return status_ = Status::Waiting;
    while (!stack_.empty() && stack_.back().next >= stack_.back().steps->size()) {
        auto& f = stack_.back();
        if (f.loop && ++f.row < f.rows.items.size()) f.next = 0;
        else stack_.pop_back();
    }
    if (stack_.empty()) { status_ = Status::Finished; finish("Finished: " + std::to_string(executed_) + " steps, " + std::to_string(failures_) + " failed"); return status_; }
    Frame& frame = stack_.back(); const Step& step = (*frame.steps)[frame.next];
    std::string id, label;
    for (auto it = stack_.rbegin(); it != stack_.rend(); ++it) if (it->loop) { id = it->rows.items[it->row].id; label = it->rows.items[it->row].label; break; }
    auto value = [&](size_t i) { return expandRows(step.args[i], id, label); };
    text_ = expandRows(step.text, id, label);
    if (!timing_) { started_ = now; timing_ = true; }
    std::string error, message;
    bool waiting = false;
    if (step.command == "open") { Forms::Params p; for (size_t i = 1; i < step.args.size(); ++i) { auto a = value(i); auto pos = a.find('='); p[a.substr(0, pos)] = a.substr(pos + 1); } target_.open(value(0), p); }
    else if (step.command == "set") target_.set(value(0), value(1));
    else if (step.command == "action") { error = target_.actionProblem(value(0)); if (error.empty()) { auto r = target_.runAction(value(0)); message = r.message; if (!r.ok) error = r.message.empty() ? "Action failed" : r.message; } }
    else if (step.command == "wait" || step.command == "wait-for" || step.command == "pause") {
        double seconds = step.command == "wait-for" ? std::chrono::duration<double>(timeout_).count() : step.args.empty() ? 600.0 : std::stod(value(0));
        bool done = step.command == "wait" ? !target_.backgroundWork() : step.command == "wait-for" ? target_.get(value(0)) == value(1) : false;
        if (!done && now - started_ >= std::chrono::duration<double>(seconds)) { if (step.command != "pause") error = "Timed out"; }
        else if (!done) waiting = true;
    } else if (step.command == "expect" || step.command == "expect-contains") { auto actual = target_.get(value(0)); if (step.command == "expect" ? actual != value(1) : actual.find(value(1)) == std::string::npos) error = "Expected " + value(1) + "; got " + actual; }
    else if (step.command == "timeout") timeout_ = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::stod(value(0))));
    else if (step.command == "on-error") continuing_ = value(0) == "continue";
    else if (step.command == "log") report_ << "Log: " << value(0) << '\n';
    else if (step.command == "section") { if (!section_.empty()) report_ << "Section " << section_ << ": " << sectionSteps_ << " steps, " << sectionFailures_ << " failed\n"; section_ = value(0); sectionSteps_ = sectionFailures_ = 0; report_ << "Section: " << section_ << '\n'; LOG_NOTICE("Automation", "Section: " << section_); }
    if (waiting) return status_ = Status::Waiting;
    ++executed_; ++sectionSteps_; if (!error.empty()) { ++failures_; ++sectionFailures_; }
    report_ << "Line " << step.line << ": " << text_ << " | " << (error.empty() ? "OK" : "FAILED: " + error) << " | " << std::chrono::duration<double>(now - started_).count() << "s";
    if (!message.empty()) report_ << " | " << message;
    report_ << '\n' << std::flush;
    timing_ = false; next_ = now + delay_; ++frame.next;
    if (!error.empty()) {
        if (!continuing_) { status_ = Status::Failed; finish("Failed at line " + std::to_string(step.line)); return status_; }
        while (!stack_.empty()) { auto& f = stack_.back(); if (f.loop) { f.next = f.steps->size(); break; } if (f.steps == &recipe_.steps) { while (f.next < f.steps->size() && (*f.steps)[f.next].command != "section") ++f.next; break; } stack_.pop_back(); }
    } else if (step.command == "each") { auto rows = target_.rows(value(0), step.args.size() == 2 ? std::stoull(value(1)) : 100000); if (!rows.items.empty()) stack_.push_back({&step.body, 0, std::move(rows), 0, true}); }
    else if (step.command == "if" || step.command == "if-not") { bool equal = target_.get(value(0)) == value(1); if ((step.command == "if" && equal) || (step.command == "if-not" && !equal)) stack_.push_back({&step.body, 0, {}, 0, false}); }
    return status_ = Status::Running;
}
}
