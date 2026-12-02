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
#pragma once

#include "Recipe.h"
#include "../Forms/Form.h"
#include <chrono>
#include <cstddef>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

class ManagerModel;
namespace Library { class Indexer; }

// Runs a Recipe (Recipe.h) against Manage, a step at a time, writing a report
// as it goes. The runner never blocks or sleeps: whoever owns it calls
// advance() repeatedly (ManagerUI once a frame; tests in a loop, with a clock
// of their own), and keeps Manage running meanwhile (ManagerModel::update
// every frame, as the manager does), since downloads and copies finish there.
namespace Automation
{
    // What the steps act on: Manage, through its model (ModelTarget, below,
    // headless) or through its window. Keys and actions are Forms::Model's
    // ("download:isInstalled", "system.create").
    class Target
    {
    public:
        virtual ~Target() = default;

        // Show form with params, as choosing it in Manage would, leaving the
        // screen shown now first. Why it couldn't (no such screen), or "".
        virtual std::string open(const std::string& form, const Forms::Params& params) = 0;

        // A binding of the screen shown, as typing or choosing the value would set it
        virtual void set(const std::string& key, const std::string& value) = 0;
        virtual std::string get(const std::string& key) = 0;
        virtual Forms::Rows rows(const std::string& key, size_t limit) = 0;

        // Why the action can't run now, or "" (Forms::Model::actionProblem)
        virtual std::string actionProblem(const std::string& action) = 0;
        // Runs it and handles its result as Manage would (e.g. going to the
        // screen it opens); returns the result, whose message the report shows
        virtual Forms::Model::Result runAction(const std::string& action) = 0;

        // Downloads, release checks, copies or the library being read again:
        // anything a wait step waits for
        virtual bool backgroundWork() = 0;

        // The screen's own messages and statuses as it shows them now
        // (key, value), for the report after a step fails; none by default
        virtual std::vector<std::pair<std::string, std::string>> notes() { return {}; }
    };

    // Manage's model with no window: what the recipe tests run against.
    // Opening a screen leaves the current one (ManagerModel::leaving), and
    // drops its unsaved changes if it warns, as leaving a second time does in
    // Manage; then the model's setScreen and the built-in form's defaults, as
    // ManagerUI shows a screen. An action's result goes where Manage would
    // (open, replace, back); a reload it asks for doesn't happen here.
    class ModelTarget : public Target
    {
    public:
        // library: Manage's library, whose re-reads count as background work
        // (a launcher a download made is only offered once it's read); may be null
        explicit ModelTarget(ManagerModel& model, Library::Indexer* library = nullptr);

        std::string open(const std::string& form, const Forms::Params& params) override;
        void set(const std::string& key, const std::string& value) override;
        std::string get(const std::string& key) override;
        Forms::Rows rows(const std::string& key, size_t limit) override;
        std::string actionProblem(const std::string& action) override;
        Forms::Model::Result runAction(const std::string& action) override;
        bool backgroundWork() override;
        // The built-in form's shown notes and values whose key names a message or a status
        std::vector<std::pair<std::string, std::string>> notes() override;

    private:
        void show(const std::string& form, const Forms::Params& params);

        ManagerModel& model_;
        Library::Indexer* library_;
        std::vector<std::pair<std::string, Forms::Params>> history_;   // the screens Back would return through
    };

    enum class State
    {
        Running,    // a step ran; more to come
        Waiting,    // a wait, wait-for or pause is under way, or the delay between steps
        Finished,   // every step was run (see Runner::succeeded: some may have failed under on-error continue)
        Failed,     // a step failed under on-error stop, or the recipe has errors and nothing ran
        Stopped     // stop() was called
    };

    class Runner
    {
    public:
        using Clock = std::chrono::steady_clock;

        struct Options
        {
            std::string recipePath;     // the report's header; its file name is recipeName()
            std::string root;           // RetroFE's root: the report's header, and where BUILD.txt is looked for
            std::string reportPath;     // the report, written (UTF-8 path) and flushed after every step; "" for none
            Clock::duration stepDelay = Clock::duration::zero();   // between steps, so a person can follow them
        };

        // Writes the report's header straight away. A recipe with errors ends
        // here: the report lists them, and the runner is Failed (at the first).
        Runner(Target& target, Recipe recipe, Options options);
        // Its frames point into its recipe
        Runner(const Runner&) = delete;
        Runner& operator=(const Runner&) = delete;

        // Runs at most one step, or checks the one under way (a wait) or the
        // delay; now is the time (any steady clock, a fake one in the tests).
        // Once Finished, Failed or Stopped it stays so and does nothing.
        State advance(Clock::time_point now);

        // Ends it where it is; the report says Stopped
        void stop();

        State state() const { return state_; }
        bool done() const { return state_ == State::Finished || state_ == State::Failed || state_ == State::Stopped; }
        // For callers' exit status: every step was run and none failed
        bool succeeded() const { return state_ == State::Finished && failures_ == 0; }

        // Progress, for display
        const std::string& recipeName() const { return name_; }
        size_t stepNumber() const { return number_; }   // the step under way, or the last one run: its Step::number; 0 before any
        size_t stepCount() const { return recipe_.stepCount; }
        const std::string& stepText() const { return text_; }   // that step's line, variables expanded
        const std::string& section() const { return section_; } // "" before the first section
        size_t stepsRun() const { return run_; }   // steps run so far, each time round an each counted
        size_t failures() const { return failures_; }
        // The report's last line once done: "Finished: N steps, M failed", "Stopped" or "Failed at line L"
        const std::string& outcome() const { return outcome_; }
        // The last step that failed, "line L: why", or "" (what Manage shows
        // when the recipe stops there)
        const std::string& lastError() const { return lastError_; }

    private:
        // Where the steps are: a block's body and the next step of it
        struct Frame
        {
            const std::vector<Step>* steps = nullptr;
            size_t next = 0;
            bool loop = false;                  // an each: its body once per row
            std::vector<Forms::Row> rows;
            size_t row = 0;
        };

        void begin(const Step& step, Clock::time_point now);
        bool checkWait(Clock::time_point now);   // true once the step under way is over
        void complete(const std::string& error, const std::string& note, Clock::time_point now);
        void skip();                              // on-error continue: past what's left of a section or a row
        void settle();                            // the cursor onto the next step, through ends of blocks
        void finish(State state, const std::string& outcome);
        void closeSection();
        void write(const std::string& line);
        std::string expandRowOf(const std::string& text) const;   // ${row.*} of the innermost each's row, and captures
        std::string value(size_t arg) const;      // the step under way's argument, ${row.*} expanded

        Target& target_;
        Recipe recipe_;
        Options options_;
        std::ofstream report_;
        std::string name_;
        Variables captures_;   // capture's variables, by name, as last read

        std::vector<Frame> frames_;
        const Step* step_ = nullptr;     // the step under way or last run
        bool entering_ = false;          // step_ is a block to go into (an if that held, an each with rows)
        std::vector<Forms::Row> rows_;   // and an each's rows, for its frame
        Clock::time_point now_{};        // the last advance's
        bool waiting_ = false;           // step_ is a wait, wait-for or pause not yet over
        Clock::time_point started_{};    // when step_ began
        Clock::time_point readyAt_{};    // the next step may begin then (the delay)
        Clock::duration limit_{};        // the wait under way fails after this long
        Clock::duration timeout_ = std::chrono::seconds(600);   // for wait-for
        bool continueOnError_ = false;

        State state_ = State::Running;
        size_t number_ = 0;
        std::string text_;
        std::string section_;
        size_t run_ = 0;
        size_t failures_ = 0;
        bool sectionOpen_ = false;
        size_t sectionRun_ = 0;
        size_t sectionFailures_ = 0;
        Clock::time_point sectionStarted_{};
        std::string outcome_;
        std::string lastError_;
    };
}
