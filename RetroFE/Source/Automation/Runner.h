#pragma once
#include "Recipe.h"
#include "../Forms/Form.h"
#include <chrono>
#include <fstream>

class ManagerModel;
namespace Automation {
// The UI adapter owns navigation and updates its model before calling advance.
class Target {
public:
    virtual ~Target() = default;
    virtual void open(const std::string&, const Forms::Params&) = 0;
    virtual void set(const std::string&, const std::string&) = 0;
    virtual std::string get(const std::string&) = 0;
    virtual Forms::Rows rows(const std::string&, size_t) = 0;
    virtual std::string actionProblem(const std::string&) = 0;
    virtual Forms::Model::Result runAction(const std::string&) = 0;
    virtual bool backgroundWork() const = 0;
};
class ModelTarget : public Target {
public:
    explicit ModelTarget(ManagerModel& model) : model_(model) {}
    void open(const std::string&, const Forms::Params&) override;
    void set(const std::string&, const std::string&) override;
    std::string get(const std::string&) override;
    Forms::Rows rows(const std::string&, size_t) override;
    std::string actionProblem(const std::string&) override;
    Forms::Model::Result runAction(const std::string&) override;
    bool backgroundWork() const override;
private:
    ManagerModel& model_;
};
enum class Status { Running, Waiting, Finished, Failed, Stopped };
class Runner {
public:
    using Clock = std::chrono::steady_clock;
    Runner(Target&, const Recipe&, const std::string& recipePath, const std::string& root,
           const std::string& reportPath, Clock::duration delay = Clock::duration::zero());
    Status advance(Clock::time_point now);
    void stop();
    Status status() const { return status_; }
    bool success() const { return status_ == Status::Finished && failures_ == 0; }
    size_t stepNumber() const { return executed_; }
    size_t stepCount() const { return count_; }
    const std::string& stepText() const { return text_; }
    const std::string& recipeName() const { return name_; }
private:
    struct Frame { const std::vector<Step>* steps; size_t next = 0; Forms::Rows rows; size_t row = 0; bool loop = false; };
    void finish(const std::string&);
    Target& target_;
    Recipe recipe_;
    std::vector<Frame> stack_;
    std::ofstream report_;
    std::string name_, text_, section_;
    Status status_ = Status::Running;
    Clock::duration delay_, timeout_ = std::chrono::seconds(600);
    Clock::time_point next_{}, started_{};
    bool timing_ = false, continuing_ = false;
    size_t executed_ = 0, failures_ = 0, count_ = 0, sectionSteps_ = 0, sectionFailures_ = 0;
};
}
