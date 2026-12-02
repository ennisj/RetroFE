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

#include "Runner.h"
#include <memory>
#include <string>
#include <vector>

// `retrofe --automate FILE [--automate FILE ...] [--automate-quit]`: the
// recipes run one after another in Manage, in RetroFE's window (ManagerUI
// owns the Session and advances it once a frame). Kept free of SDL and of
// ManagerUI so the command line and the order of things are tested.
namespace Automation
{
    struct CommandLine
    {
        std::vector<std::string> recipes;   // in the order given, as given
        bool quit = false;                  // --automate-quit
        // Every other argument, in order, the program's name first: what
        // RetroFE's other options are read from, as if these weren't there
        std::vector<std::string> rest;
        std::string error;                  // e.g. --automate with no file; nothing should run
    };

    // --automate takes the next argument as its file, whatever it looks like
    // (a file may start with "-"); --automate=FILE works too
    CommandLine parseCommandLine(const std::vector<std::string>& arguments);

    // <root>/automation/<recipe's stem>-report.txt
    std::string reportPathFor(const std::string& root, const std::string& recipePath);

    // Exit codes once the recipes are over (or RetroFE closed while they ran)
    enum ExitCode
    {
        ExitSucceeded = 0,   // every recipe finished, nothing failed
        ExitFailed = 1,      // a step failed, or the run was stopped
        ExitUnreadable = 2   // a recipe couldn't be read or parsed: nothing ran
    };

    class Session
    {
    public:
        using Clock = Runner::Clock;

        struct Options
        {
            std::vector<std::string> recipes;
            std::string root;                                      // RetroFE's root: the reports go in <root>/automation
            bool quit = false;                                     // --automate-quit
            Clock::duration stepDelay = std::chrono::milliseconds(400);   // so a person can follow
        };

        explicit Session(Options options);

        // Loads every recipe at the first call, once the target has no
        // background work (Manage reading the library as it opens); a recipe
        // with errors is reported and none runs. Then one runner step (or
        // wait) at a time, the next recipe starting when one finishes. Does
        // nothing once done.
        void advance(Target& target, Clock::time_point now);

        // Escape confirmed, or RetroFE closing: the recipe under way says so
        // in its report, and no other runs
        void stop();

        bool started() const { return started_; }
        bool done() const { return done_; }
        // Running: started and not done (Manage holds its reload, takes no input)
        bool running() const { return started_ && !done_; }
        bool quitWhenDone() const { return options_.quit; }

        // ExitCode; ExitFailed before the end
        int exitCode() const;

        // "Automation: starter.txt, step 12 of 40: open download-core core=fceumm"
        // while running; "" otherwise
        std::string progress() const;

        // Once done, what Manage shows:
        //   Automation finished: 52 steps, no failures
        //   Automation finished: 52 steps, 2 failed, see automation\starter-report.txt
        //   Automation stopped at starter.txt line 12: <why>. See automation\starter-report.txt
        //   Automation stopped by you at starter.txt step 12 of 40. See ...
        //   Automation didn't start: starter.txt has errors, see ...
        std::string outcome() const { return outcome_; }
        // Whether outcome() is an error (a step failed under on-error stop, or
        // a recipe has errors): Manage keeps that screen and message shown
        bool outcomeIsError() const { return outcomeIsError_; }

        // The recipe under way, or the last one; null before the start
        const Runner* runner() const { return runner_.get(); }

    private:
        void startNext(Target& target);
        void finish();
        std::string reportName(size_t recipe) const;   // automation\<stem>-report.txt

        Options options_;
        std::vector<Recipe> recipes_;
        bool started_ = false;
        bool done_ = false;
        bool stopped_ = false;
        bool unreadable_ = false;
        size_t current_ = 0;                  // the recipe runner_ runs
        std::unique_ptr<Runner> runner_;
        size_t steps_ = 0;                    // run by the recipes before the current one
        size_t failures_ = 0;                 // likewise, the steps that failed
        std::vector<size_t> failedRecipes_;   // those that finished with failures, or failed
        std::string outcome_;
        bool outcomeIsError_ = false;
    };
}
