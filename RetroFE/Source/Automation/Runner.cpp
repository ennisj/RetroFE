/* This file is part of RetroFE.
 *
 * RetroFE is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * RetroFE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with RetroFE.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "Runner.h"
#include "../Library/Indexer.h"
#include "../Manager/ManagerModel.h"
#include "../Utility/Log.h"
#include <cctype>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace
{
    using Clock = Automation::Runner::Clock;

    // Seconds as the parser checked them (digits, maybe a fraction), whatever the locale's decimal point
    Clock::duration toDuration(const std::string& seconds)
    {
        std::istringstream in(seconds);
        in.imbue(std::locale::classic());
        double value = 0;
        in >> value;
        return std::chrono::round<Clock::duration>(std::chrono::duration<double>(value));
    }

    std::string describe(Clock::duration duration)
    {
        std::ostringstream text;
        text << std::fixed << std::setprecision(1) << std::chrono::duration<double>(duration).count() << " s";
        return text.str();
    }

    std::string inQuotes(const std::string& text)
    {
        return "\"" + text + "\"";
    }

    std::string count(size_t n, const std::string& one, const std::string& many)
    {
        return std::to_string(n) + " " + (n == 1 ? one : many);
    }

    std::string localTime()
    {
        std::time_t now = std::time(nullptr);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &now);
#else
        localtime_r(&now, &local);
#endif
        char text[32] = "";
        std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local);
        return text;
    }

    // The test builds' BUILD.txt (branch, commit, date, subject, run): its
    // first line. Deploys put it beside retrofe.exe, in <root>/retrofe.
    std::string buildLine(const std::string& root)
    {
        for (const fs::path& file : { fs::u8path(root) / "retrofe" / "BUILD.txt", fs::u8path(root) / "BUILD.txt" }) {
            std::ifstream in(file, std::ios::binary);
            std::string line;
            if (!in || !std::getline(in, line)) continue;
            if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (!line.empty()) return line;
        }
        return "";
    }

    bool namesMessageOrStatus(const std::string& key)
    {
        std::string lower;
        for (char c : key.substr(key.find(':') + 1)) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return lower.find("message") != std::string::npos || lower.find("status") != std::string::npos;
    }

    void collectNotes(const std::vector<Forms::Field>& fields, Forms::Model& model, std::set<std::string>& seen,
                      std::vector<std::pair<std::string, std::string>>& notes)
    {
        for (const Forms::Field& field : fields) {
            if (!Forms::isVisible(field, model)) continue;
            if (!field.bind.empty() && namesMessageOrStatus(field.bind) && seen.insert(field.bind).second) {
                std::string value = model.get(field.bind);
                if (!value.empty()) notes.emplace_back(field.bind, value);
            }
            collectNotes(field.children, model, seen, notes);
        }
    }
}

namespace Automation
{

// --- ModelTarget ---------------------------------------------------------------------------

ModelTarget::ModelTarget(ManagerModel& model, Library::Indexer* library)
    : model_(model)
    , library_(library)
{
}

void ModelTarget::show(const std::string& form, const Forms::Params& params)
{
    model_.setScreen(form, params);
    // As ManagerUI does when it shows a form: fields' defaults reach the model
    std::string error;
    if (const char* xml = Forms::builtinForm(form)) {
        if (auto parsed = Forms::parse(xml, error)) Forms::applyDefaults(*parsed, model_);
    }
}

std::string ModelTarget::open(const std::string& form, const Forms::Params& params)
{
    if (!Forms::builtinForm(form)) {
        return "There's no screen called " + form + ".";
    }
    const Manager::Screen current = model_.screen();
    if (!current.form.empty() && !model_.leaving(current).empty()) {
        model_.discard(current);
    }
    history_.emplace_back(form, params);
    show(form, params);
    return "";
}

void ModelTarget::set(const std::string& key, const std::string& value)
{
    model_.set(key, value);
}

std::string ModelTarget::get(const std::string& key)
{
    return model_.get(key);
}

Forms::Rows ModelTarget::rows(const std::string& key, size_t limit)
{
    return model_.rows(key, limit);
}

std::string ModelTarget::actionProblem(const std::string& action)
{
    return model_.actionProblem(action);
}

Forms::Model::Result ModelTarget::runAction(const std::string& action)
{
    Forms::Model::Result result = model_.runAction(action);
    if (!result.ok) {
        return result;
    }
    if (!result.open.empty()) {
        Forms::Params params = result.params;
        if (result.keepParams) {
            for (const auto& [name, value] : model_.screen().params) params.emplace(name, value);   // the result's win
        }
        if (result.replace && !history_.empty()) history_.pop_back();
        history_.emplace_back(result.open, params);
        show(result.open, params);
    }
    else if (result.back && history_.size() > 1) {
        history_.pop_back();
        show(history_.back().first, history_.back().second);
    }
    return result;
}

bool ModelTarget::backgroundWork()
{
    return model_.backgroundWork() || (library_ && library_->status().state == Library::Indexer::State::Building);
}

std::vector<std::pair<std::string, std::string>> ModelTarget::notes()
{
    std::vector<std::pair<std::string, std::string>> result;
    const char* xml = Forms::builtinForm(model_.screen().form);
    std::string error;
    auto form = xml ? Forms::parse(xml, error) : nullptr;
    if (form) {
        std::set<std::string> seen;
        collectNotes(form->fields, model_, seen, result);
    }
    return result;
}

// --- Runner --------------------------------------------------------------------------------

Runner::Runner(Target& target, Recipe recipe, Options options)
    : target_(target)
    , recipe_(std::move(recipe))
    , options_(std::move(options))
{
    name_ = fs::u8path(options_.recipePath).filename().u8string();
    if (!options_.reportPath.empty()) {
        fs::path report = fs::u8path(options_.reportPath);
        std::error_code ec;
        if (report.has_parent_path()) fs::create_directories(report.parent_path(), ec);
        report_.open(report, std::ios::binary | std::ios::trunc);
        if (!report_) {
            LOG_WARNING("Automation", "Could not write the report " << options_.reportPath);
        }
    }
    write("RetroFE setup recipe report");
    write("Recipe: " + options_.recipePath);
    write("Root: " + options_.root);
    write("Started: " + localTime());
    std::string build = buildLine(options_.root);
    if (!build.empty()) write("Build: " + build);
    write("");
    LOG_NOTICE("Automation", "Running " << options_.recipePath
               << (options_.reportPath.empty() ? std::string() : ", report in " + options_.reportPath));

    if (!recipe_.errors.empty()) {
        // Nothing runs: every error is listed, to be fixed at once
        for (const ParseError& error : recipe_.errors) {
            write((error.line ? "Line " + std::to_string(error.line) + ": " : std::string()) + error.message);
        }
        finish(State::Failed, "Failed at line " + std::to_string(recipe_.errors.front().line));
        return;
    }
    Frame top;
    top.steps = &recipe_.steps;
    frames_.push_back(top);
    settle();   // nothing to run: finished already
}

State Runner::advance(Clock::time_point now)
{
    if (done()) {
        return state_;
    }
    now_ = now;
    if (waiting_) {
        if (!checkWait(now)) state_ = State::Waiting;
        return state_;
    }
    if (now < readyAt_) {
        return state_ = State::Waiting;
    }
    // settle() keeps the cursor on a step whenever the runner isn't done
    const Frame& frame = frames_.back();
    begin((*frame.steps)[frame.next], now);
    return state_;
}

void Runner::stop()
{
    if (done()) {
        return;
    }
    if (waiting_ && step_) {
        write("Line " + std::to_string(step_->line) + ": " + text_ + " -- stopped");
    }
    finish(State::Stopped, "Stopped");
}

std::string Runner::expandRowOf(const std::string& text) const
{
    // One pass, so a value that itself holds ${...} is left as it is. The
    // parser let through only ${row.*} inside each and names captured earlier
    // in the file; one whose capture hasn't run (it was in an if that didn't
    // hold) is empty.
    std::string result;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.compare(at, 2, "${") == 0 ? text.find('}', at + 2) : std::string::npos;
        if (end == std::string::npos) {
            result += text[at++];
            continue;
        }
        const std::string name = text.substr(at + 2, end - at - 2);
        if (name == "row.id" || name == "row.label") {
            for (auto frame = frames_.rbegin(); frame != frames_.rend(); ++frame) {
                if (frame->loop) {
                    const Forms::Row& row = frame->rows[frame->row];
                    result += name == "row.id" ? row.id : row.label;
                    break;
                }
            }
        }
        else {
            auto found = captures_.find(name);
            if (found != captures_.end()) result += found->second;
        }
        at = end + 1;
    }
    return result;
}

std::string Runner::value(size_t arg) const
{
    return arg < step_->args.size() ? expandRowOf(step_->args[arg]) : std::string();
}

void Runner::begin(const Step& step, Clock::time_point now)
{
    step_ = &step;
    started_ = now;
    number_ = step.number;
    text_ = expandRowOf(step.text);
    entering_ = false;
    rows_.clear();

    const std::string& command = step.command;
    std::string error;
    std::string note;
    if (command == "open") {
        Forms::Params params;
        for (size_t i = 1; i < step.args.size(); i++) {
            std::string param = value(i);
            size_t equals = param.find('=');
            params[param.substr(0, equals)] = param.substr(equals + 1);
        }
        error = target_.open(value(0), params);
    }
    else if (command == "set") {
        target_.set(value(0), value(1));
    }
    else if (command == "capture") {
        std::string captured = target_.get(value(1));
        note = inQuotes(captured);
        captures_[value(0)] = std::move(captured);
    }
    else if (command == "action") {
        error = target_.actionProblem(value(0));
        if (error.empty()) {
            Forms::Model::Result result = target_.runAction(value(0));
            if (result.ok) note = result.message;
            else error = result.message.empty() ? "It didn't run, and Manage gave no reason" : result.message;
        }
    }
    else if (command == "wait" || command == "wait-for" || command == "pause") {
        waiting_ = true;
        limit_ = command == "wait-for" ? timeout_ : toDuration(step.args.empty() ? "600" : value(0));
        if (!checkWait(now)) state_ = State::Waiting;
        return;
    }
    else if (command == "expect" || command == "expect-contains") {
        std::string actual = target_.get(value(0));
        if (command == "expect" && actual != value(1)) {
            error = value(0) + " is " + inQuotes(actual) + ", not " + inQuotes(value(1));
        }
        else if (command == "expect-contains" && actual.find(value(1)) == std::string::npos) {
            error = value(0) + " is " + inQuotes(actual) + ", without " + inQuotes(value(1));
        }
    }
    else if (command == "timeout") {
        timeout_ = toDuration(value(0));
    }
    else if (command == "on-error") {
        continueOnError_ = value(0) == "continue";
    }
    else if (command == "log") {
        write("Log: " + value(0));
    }
    else if (command == "section") {
        closeSection();
        section_ = value(0);
        sectionOpen_ = true;
        sectionRun_ = 0;
        sectionFailures_ = 0;
        sectionStarted_ = now;
        write("Section: " + section_);
        LOG_NOTICE("Automation", name_ << ": " << section_);
    }
    else if (command == "each") {
        // Read once, as the loop starts: what its steps change doesn't change the rows it goes through
        size_t limit = step.args.size() == 2 ? static_cast<size_t>(std::stoul(value(1))) : 100000;
        rows_ = target_.rows(value(0), limit).items;
        if (rows_.size() > limit) rows_.resize(limit);
        entering_ = !rows_.empty();
        note = count(rows_.size(), "row", "rows");
    }
    else if (command == "if" || command == "if-not") {
        std::string actual = target_.get(value(0));
        entering_ = (actual == value(1)) == (command == "if");
        note = entering_ ? "yes" : "no: " + value(0) + " is " + inQuotes(actual);
    }
    complete(error, note, now);
}

bool Runner::checkWait(Clock::time_point now)
{
    const std::string& command = step_->command;
    const Clock::duration elapsed = now - started_;
    std::string actual;
    bool over = false;
    if (command == "pause") {
        over = elapsed >= limit_;
    }
    else if (command == "wait") {
        over = !target_.backgroundWork();
    }
    else {
        actual = target_.get(value(0));
        over = actual == value(1);
    }
    if (over) {
        complete("", "", now);
        return true;
    }
    if (elapsed >= limit_) {
        complete(command == "wait" ? "Still busy after " + describe(limit_)
                                   : value(0) + " is still " + inQuotes(actual) + " after " + describe(limit_),
                 "", now);
        return true;
    }
    return false;
}

void Runner::complete(const std::string& error, const std::string& note, Clock::time_point now)
{
    const Step& step = *step_;
    waiting_ = false;
    run_++;
    if (step.command != "section") sectionRun_++;
    if (!error.empty()) {
        failures_++;
        sectionFailures_++;
        lastError_ = "line " + std::to_string(step.line) + ": " + error;
    }
    // log and section wrote their own lines
    if (step.command != "log" && step.command != "section") {
        std::string line = "Line " + std::to_string(step.line) + ": " + text_ + " -- " + (error.empty() ? "OK" : "FAILED")
                         + " (" + describe(now - started_) + ")";
        if (!error.empty()) line += ": " + error;
        else if (!note.empty()) line += ": " + note;
        write(line);
        if (!error.empty()) {
            for (const auto& [key, value] : target_.notes()) write("    " + key + " = " + value);
        }
    }

    readyAt_ = now + options_.stepDelay;
    frames_.back().next++;
    if (!error.empty()) {
        if (!continueOnError_) {
            finish(State::Failed, "Failed at line " + std::to_string(step.line));
            return;
        }
        skip();
    }
    else if (entering_) {
        Frame body;
        body.steps = &step.body;
        body.loop = step.command == "each";
        body.rows = std::move(rows_);
        frames_.push_back(std::move(body));
    }
    entering_ = false;
    rows_.clear();
    state_ = State::Running;
    settle();
}

void Runner::skip()
{
    // Inside each: on to its next row
    for (size_t i = frames_.size(); i-- > 0;) {
        if (frames_[i].loop) {
            frames_.resize(i + 1);
            frames_[i].next = frames_[i].steps->size();
            return;
        }
    }
    // Elsewhere: on to the next section of the recipe's top level, or its end
    frames_.resize(1);
    Frame& top = frames_.front();
    while (top.next < top.steps->size() && (*top.steps)[top.next].command != "section") top.next++;
}

void Runner::settle()
{
    while (!frames_.empty()) {
        Frame& top = frames_.back();
        if (top.next < top.steps->size()) {
            return;
        }
        if (top.loop && top.row + 1 < top.rows.size()) {
            top.row++;
            top.next = 0;
            continue;
        }
        frames_.pop_back();
    }
    // Always "N steps", for scripts that read the line
    finish(State::Finished, "Finished: " + std::to_string(run_) + " steps, " + std::to_string(failures_) + " failed");
}

void Runner::closeSection()
{
    if (!sectionOpen_) {
        return;
    }
    sectionOpen_ = false;
    write("Section " + section_ + ": " + count(sectionRun_, "step", "steps") + ", " + std::to_string(sectionFailures_)
          + " failed (" + describe(now_ - sectionStarted_) + ")");
    write("");
}

void Runner::finish(State state, const std::string& outcome)
{
    closeSection();
    state_ = state;
    outcome_ = outcome;
    waiting_ = false;
    frames_.clear();
    write(outcome);
    LOG_NOTICE("Automation", name_ << ": " << outcome);
}

void Runner::write(const std::string& line)
{
    if (!report_.is_open()) {
        return;
    }
    // Flushed every line: the report is still useful if RetroFE is closed or crashes
    report_ << line << '\n';
    report_.flush();
}

}
