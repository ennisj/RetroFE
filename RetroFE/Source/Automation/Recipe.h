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

#include <cstddef>
#include <map>
#include <string>
#include <vector>

// Setup recipes: a test install put into a known state through Manage's own
// steps (downloads, Add a system, Add games) rather than by hand. A recipe is
// UTF-8 text, one step per line (Scripts/test-build/automation/README.md):
//
//   section RetroArch
//   open download-emulator id=emulator-retroarch
//   action download.install
//   wait
//   expect download:isInstalled yes
//
// Parsing is a pure function of the text and the variables, and checks the
// whole recipe before anything runs; Runner.h runs the steps.
namespace Automation
{
    struct Step
    {
        // The step's first word: open, set, action, wait, wait-for, expect,
        // expect-contains, timeout, pause, log, section, on-error, capture, each, if, if-not
        std::string command;

        // Its arguments, variables expanded (but ${row.id} and ${row.label},
        // which belong to the row each is on when it runs):
        //   open        the form, then NAME=VALUE words (quotes removed)
        //   set, expect, expect-contains, wait-for, if, if-not
        //               the key, then the rest of the line as it is written
        //   capture     the variable name and binding key
        //   action      the action
        //   wait        nothing, or the seconds
        //   timeout, pause  the seconds
        //   log, section    the rest of the line
        //   on-error    stop or continue
        //   each        the key, and the limit if given
        std::vector<std::string> args;

        std::string text;      // the line as written, trimmed, variables expanded as args are
        size_t line = 0;       // in the file, from 1
        size_t number = 0;     // its place among all the recipe's steps in file order, from 1 (for progress)
        std::vector<Step> body;   // each, if and if-not: the steps up to their end
    };

    struct ParseError
    {
        size_t line = 0;       // 0: the file itself (it couldn't be read)
        std::string message;
    };

    struct Recipe
    {
        std::vector<Step> steps;
        std::vector<ParseError> errors;   // every problem found, in line order; nothing runs while there are any
        size_t stepCount = 0;             // every step, those in blocks too (end isn't one)
    };

    // Names (without ${ }) and values; ROOT and RECIPE for a recipe file come from variablesFor
    using Variables = std::map<std::string, std::string>;

    Recipe parse(const std::string& text, const Variables& variables);

    // ${ROOT}: the RetroFE root, absolute, native separators, no trailing
    // separator; ${RECIPE}: the recipe file's folder, the same way
    Variables variablesFor(const std::string& recipePath, const std::string& root);

    // The file (UTF-8 path) read and parsed with variablesFor's variables; one
    // error at line 0 if it can't be read
    Recipe load(const std::string& recipePath, const std::string& root);

    // ${row.id} and ${row.label} replaced with the row's, in one pass (a
    // value that itself contains ${row.id} is left as it is)
    std::string expandRow(const std::string& text, const std::string& id, const std::string& label);
}
