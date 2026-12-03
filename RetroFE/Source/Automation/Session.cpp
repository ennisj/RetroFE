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
#include "Session.h"
#include "../Utility/Log.h"
#include <filesystem>

namespace fs = std::filesystem;

namespace
{
    bool isAutomate(const std::string& argument)
    {
        return argument == "--automate" || argument == "-automate";
    }

    bool isQuit(const std::string& argument)
    {
        return argument == "--automate-quit" || argument == "-automate-quit";
    }

    std::string fileName(const std::string& path)
    {
        return fs::u8path(path).filename().u8string();
    }

    std::string reportFile(const std::string& recipePath)
    {
        return fs::u8path(recipePath).stem().u8string() + "-report.txt";
    }
}

namespace Automation
{

CommandLine parseCommandLine(const std::vector<std::string>& arguments)
{
    CommandLine result;
    for (size_t i = 0; i < arguments.size(); i++) {
        const std::string& argument = arguments[i];
        if (i == 0) {
            result.rest.push_back(argument);   // the program
        }
        else if (isAutomate(argument)) {
            if (i + 1 >= arguments.size() || arguments[i + 1].empty()) {
                result.error = argument + " needs a recipe file";
            }
            else {
                result.recipes.push_back(arguments[++i]);
            }
        }
        else if (argument.rfind("--automate=", 0) == 0 || argument.rfind("-automate=", 0) == 0) {
            std::string file = argument.substr(argument.find('=') + 1);
            if (file.empty()) result.error = argument.substr(0, argument.find('=')) + " needs a recipe file";
            else result.recipes.push_back(file);
        }
        else if (isQuit(argument)) {
            result.quit = true;
        }
        else {
            result.rest.push_back(argument);
        }
    }
    if (result.error.empty() && result.quit && result.recipes.empty()) {
        result.error = "--automate-quit goes with --automate FILE";
    }
    return result;
}

std::string reportPathFor(const std::string& root, const std::string& recipePath)
{
    return (fs::u8path(root) / "automation" / fs::u8path(reportFile(recipePath))).u8string();
}

Session::Session(Options options)
    : options_(std::move(options))
{
}

std::string Session::reportName(size_t recipe) const
{
    // As the owner finds it under the install, in the platform's own separators
    return (fs::path("automation") / fs::u8path(reportFile(options_.recipes[recipe]))).make_preferred().u8string();
}

void Session::advance(Target& target, Clock::time_point now)
{
    if (done_) {
        return;
    }
    if (!started_) {
        // Manage reads the library as it opens: the first step would find
        // nothing there yet, or be told to wait
        if (target.backgroundWork()) {
            return;
        }
        started_ = true;
        std::vector<size_t> unreadable;
        for (size_t i = 0; i < options_.recipes.size(); i++) {
            recipes_.push_back(load(options_.recipes[i], options_.root));
            if (!recipes_.back().errors.empty()) unreadable.push_back(i);
        }
        if (!unreadable.empty()) {
            // Nothing runs: the reports of those with errors list them all
            std::string names;
            std::string reports;
            for (size_t i : unreadable) {
                for (const ParseError& error : recipes_[i].errors) {
                    LOG_NOTICE("Automation", fileName(options_.recipes[i]) << (error.line ? " line " + std::to_string(error.line) : std::string())
                               << ": " << error.message);
                }
                Runner::Options runnerOptions{ options_.recipes[i], options_.root, reportPathFor(options_.root, options_.recipes[i]) };
                runner_ = std::make_unique<Runner>(target, std::move(recipes_[i]), runnerOptions);
                names += (names.empty() ? "" : ", ") + fileName(options_.recipes[i]);
                reports += (reports.empty() ? "" : ", ") + reportName(i);
            }
            unreadable_ = true;
            failedRecipes_ = unreadable;
            done_ = true;
            outcome_ = "Automation didn't start: " + names + (unreadable.size() == 1 ? " has" : " have") + " errors, see " + reports;
            outcomeIsError_ = true;
            LOG_NOTICE("Automation", outcome_);
            return;
        }
        LOG_NOTICE("Automation", "Running " << options_.recipes.size() << (options_.recipes.size() == 1 ? " recipe" : " recipes"));
        if (recipes_.empty()) {
            finish();
            return;
        }
        startNext(target);
    }
    runner_->advance(now);
    if (!runner_->done()) {
        return;
    }
    steps_ += runner_->stepsRun();
    failures_ += runner_->failures();
    if (!runner_->succeeded()) failedRecipes_.push_back(current_);
    if (runner_->state() == State::Finished && current_ + 1 < recipes_.size()) {
        current_++;
        startNext(target);
    }
    else {
        finish();
    }
}

void Session::startNext(Target& target)
{
    Runner::Options runnerOptions;
    runnerOptions.recipePath = options_.recipes[current_];
    runnerOptions.root = options_.root;
    runnerOptions.reportPath = reportPathFor(options_.root, options_.recipes[current_]);
    runnerOptions.stepDelay = options_.stepDelay;
    runner_ = std::make_unique<Runner>(target, std::move(recipes_[current_]), runnerOptions);
}

void Session::stop()
{
    if (done_) {
        return;
    }
    stopped_ = true;
    if (runner_ && !runner_->done()) {
        runner_->stop();
        steps_ += runner_->stepsRun();
        failures_ += runner_->failures();
        failedRecipes_.push_back(current_);
    }
    finish();
}

void Session::finish()
{
    done_ = true;
    if (stopped_ && !runner_) {
        outcome_ = "Automation stopped before it started.";
    }
    else if (stopped_) {
        outcome_ = "Automation stopped by you at " + runner_->recipeName() + " step " + std::to_string(runner_->stepNumber())
                 + " of " + std::to_string(runner_->stepCount()) + ". See " + reportName(current_);
    }
    else if (runner_ && runner_->state() == State::Failed) {
        outcome_ = "Automation stopped at " + runner_->recipeName() + " " + runner_->lastError()
                 + (runner_->lastError().empty() || runner_->lastError().back() == '.' ? " See " : ". See ") + reportName(current_);
        outcomeIsError_ = true;
    }
    else if (failedRecipes_.empty()) {
        outcome_ = "Automation finished: " + std::to_string(steps_) + " steps, no failures";
    }
    else {
        std::string reports;
        for (size_t i : failedRecipes_) reports += (reports.empty() ? "" : ", ") + reportName(i);
        outcome_ = "Automation finished: " + std::to_string(steps_) + " steps, " + std::to_string(failures_) + " failed, see " + reports;
    }
    LOG_NOTICE("Automation", outcome_);
}

int Session::exitCode() const
{
    if (unreadable_) {
        return ExitUnreadable;
    }
    return done_ && !stopped_ && failedRecipes_.empty() ? ExitSucceeded : ExitFailed;
}

std::string Session::progress() const
{
    if (done_) {
        return "";
    }
    if (!started_ || !runner_ || runner_->stepNumber() == 0) {
        return "Automation: " + (runner_ ? runner_->recipeName() : std::string("getting ready")) + (runner_ ? ", starting" : "");
    }
    return "Automation: " + runner_->recipeName() + ", step " + std::to_string(runner_->stepNumber()) + " of "
         + std::to_string(runner_->stepCount()) + ": " + runner_->stepText();
}

}
