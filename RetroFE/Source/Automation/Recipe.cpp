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
#include "Recipe.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace
{
    const std::string rowId = "${row.id}";
    const std::string rowLabel = "${row.label}";

    bool isSpace(char c)
    {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    std::string trim(const std::string& text)
    {
        size_t first = 0;
        while (first < text.size() && isSpace(text[first])) first++;
        size_t last = text.size();
        while (last > first && isSpace(text[last - 1])) last--;
        return text.substr(first, last - first);
    }

    // The first word (up to a space) and the rest, trimmed
    std::pair<std::string, std::string> firstWord(const std::string& text)
    {
        size_t end = 0;
        while (end < text.size() && !isSpace(text[end])) end++;
        return { text.substr(0, end), trim(text.substr(end)) };
    }

    // Words separated by spaces; a double-quoted part may hold spaces
    // ("a b", or id="a b" as one word), and its quotes are dropped
    std::vector<std::string> words(const std::string& text, bool& unclosed)
    {
        std::vector<std::string> result;
        size_t i = 0;
        unclosed = false;
        while (i < text.size()) {
            while (i < text.size() && isSpace(text[i])) i++;
            if (i == text.size()) break;
            std::string word;
            bool quoted = false;
            while (i < text.size() && (quoted || !isSpace(text[i]))) {
                if (text[i] == '"') quoted = !quoted;
                else word += text[i];
                i++;
            }
            unclosed = unclosed || quoted;
            result.push_back(word);
        }
        return result;
    }

    // Seconds: digits, with a fraction if wanted (0.5)
    bool isSeconds(const std::string& text)
    {
        size_t dot = text.find('.');
        std::string whole = text.substr(0, dot);
        std::string fraction = dot == std::string::npos ? "1" : text.substr(dot + 1);
        auto digits = [](const std::string& part) {
            return !part.empty() && part.size() <= 9 && part.find_first_not_of("0123456789") == std::string::npos;
        };
        return digits(whole) && digits(fraction);
    }

    bool isLimit(const std::string& text)
    {
        return !text.empty() && text.size() <= 9 && text.find_first_not_of("0123456789") == std::string::npos
            && text.find_first_not_of('0') != std::string::npos;
    }

    // Every ${...} of a line: an error for each one that isn't known here
    void checkVariables(const std::string& line, const Automation::Variables& variables, bool inEach,
                        std::vector<std::string>& problems)
    {
        size_t at = 0;
        while ((at = line.find("${", at)) != std::string::npos) {
            size_t end = line.find('}', at + 2);
            if (end == std::string::npos) {
                problems.push_back("A ${ isn't closed with }");
                return;
            }
            std::string name = line.substr(at + 2, end - at - 2);
            if (name == "row.id" || name == "row.label") {
                if (!inEach) problems.push_back("${" + name + "} is only known inside each");
            }
            else if (!variables.count(name)) {
                problems.push_back("Unknown variable ${" + name + "}");
            }
            at = end + 1;
        }
    }

    // The known variables replaced; ${row.*} (and unknown ones, already reported) kept
    std::string expand(const std::string& text, const Automation::Variables& variables)
    {
        std::string result;
        size_t at = 0;
        while (at < text.size()) {
            size_t start = text.find("${", at);
            size_t end = start == std::string::npos ? std::string::npos : text.find('}', start + 2);
            if (end == std::string::npos) {
                result += text.substr(at);
                break;
            }
            result += text.substr(at, start - at);
            auto found = variables.find(text.substr(start + 2, end - start - 2));
            result += found != variables.end() ? found->second : text.substr(start, end - start + 1);
            at = end + 1;
        }
        return result;
    }

    // Keeps a root or a folder as ${ROOT} promises: absolute, native separators, no trailing separator
    std::string folderText(const fs::path& folder)
    {
        std::error_code ec;
        fs::path absolute = fs::absolute(folder, ec);
        if (ec) absolute = folder;
        std::string text = absolute.lexically_normal().make_preferred().u8string();
        const std::string root = absolute.root_path().make_preferred().u8string();
        while (text.size() > root.size() && (text.back() == '/' || text.back() == '\\')) text.pop_back();
        return text;
    }
}

namespace Automation
{

Recipe parse(const std::string& text, const Variables& variables)
{
    // The steps with a key and then the rest of the line as their value
    static const std::set<std::string> keyed = { "set", "expect", "expect-contains", "wait-for", "if", "if-not" };
    static const std::set<std::string> blocks = { "each", "if", "if-not" };
    static const std::set<std::string> known = { "open", "set", "action", "wait", "wait-for", "expect", "expect-contains",
                                                 "timeout", "pause", "log", "section", "on-error", "each", "if", "if-not", "capture", "end" };

    Recipe recipe;
    // The blocks open now, outermost first: where their steps go. A body is
    // only added to while its block is the innermost, so the pointers stay good
    // (the vector holding its step doesn't grow until the block has ended).
    struct Open
    {
        std::vector<Step>* steps;
        size_t line;
        std::string command;
    };
    std::vector<Open> open = { { &recipe.steps, 0, "" } };
    Variables knownVariables = variables;

    std::istringstream input(text);
    std::string raw;
    size_t number = 0;
    while (std::getline(input, raw)) {
        number++;
        // Notepad starts UTF-8 files with a byte order mark
        if (number == 1 && raw.compare(0, 3, "\xEF\xBB\xBF") == 0) raw.erase(0, 3);
        const std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;

        std::vector<std::string> problems;
        bool inEach = false;
        for (const Open& block : open) inEach = inEach || block.command == "each";
        checkVariables(line, knownVariables, inEach, problems);

        auto [command, rest] = firstWord(line);
        Step step;
        step.command = command;
        step.line = number;
        step.text = expand(line, variables);

        if (!known.count(command)) {
            problems.push_back("Unknown step \"" + command + "\"");
        }
        else if (keyed.count(command)) {
            auto [key, value] = firstWord(rest);
            if (key.empty() || value.empty()) problems.push_back(command + " takes a key and a value");
            step.args = { expand(key, variables), expand(value, variables) };
        }
        else if (command == "log" || command == "section") {
            if (command == "section" && rest.empty()) problems.push_back("section takes a name");
            step.args = { expand(rest, variables) };
        }
        else {
            bool unclosed = false;
            for (const std::string& word : words(rest, unclosed)) step.args.push_back(expand(word, variables));
            if (unclosed) problems.push_back("A quote isn't closed");
            const std::vector<std::string>& args = step.args;
            if (command == "open") {
                if (args.empty()) problems.push_back("open takes a form, then NAME=VALUE parameters");
                for (size_t i = 1; i < args.size(); i++) {
                    if (args[i].find('=') == std::string::npos || args[i][0] == '=') {
                        problems.push_back("open's parameters are NAME=VALUE, not \"" + args[i] + "\"");
                    }
                }
            }
            else if (command == "capture") {
                const bool named = args.size() == 2 && !args[0].empty()
                    && args[0].find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == std::string::npos;
                if (!named) {
                    problems.push_back("capture takes a name (letters, digits and _) and a key");
                }
                else if (args[0] == "ROOT" || args[0] == "RECIPE" || variables.count(args[0])) {
                    problems.push_back("${" + args[0] + "} is set by RetroFE, so it can't be captured");
                }
                else {
                    // Known from here on; the runner fills it in when the step runs
                    knownVariables[args[0]] = "${" + args[0] + "}";
                }
            }
            else if (command == "action" && args.size() != 1) {
                problems.push_back("action takes one action");
            }
            else if (command == "wait" && args.size() > 1) {
                problems.push_back("wait takes at most a number of seconds");
            }
            else if ((command == "timeout" || command == "pause") && args.size() != 1) {
                problems.push_back(command + " takes a number of seconds");
            }
            else if (command == "on-error" && (args.size() != 1 || (args[0] != "stop" && args[0] != "continue"))) {
                problems.push_back("on-error takes stop or continue");
            }
            else if (command == "each" && (args.empty() || args.size() > 2)) {
                problems.push_back("each takes a key, and a limit if wanted");
            }
            else if (command == "end" && !args.empty()) {
                problems.push_back("end takes nothing");
            }
            if ((command == "wait" || command == "timeout" || command == "pause") && args.size() == 1 && !isSeconds(args[0])) {
                problems.push_back("\"" + args[0] + "\" isn't a number of seconds");
            }
            if (command == "each" && args.size() == 2 && !isLimit(args[1])) {
                problems.push_back("\"" + args[1] + "\" isn't a limit (a whole number above 0)");
            }
        }

        for (const std::string& problem : problems) recipe.errors.push_back({ number, problem });

        if (command == "end") {
            if (open.size() == 1) recipe.errors.push_back({ number, "end without each, if or if-not" });
            else open.pop_back();
        }
        else if (known.count(command)) {
            // Added even with problems, so its end still closes it and later lines are checked as they'd run
            step.number = ++recipe.stepCount;
            open.back().steps->push_back(std::move(step));
            if (blocks.count(command)) {
                open.push_back({ &open.back().steps->back().body, number, command });
            }
        }
    }
    for (size_t i = 1; i < open.size(); i++) {
        recipe.errors.push_back({ open[i].line, open[i].command + " has no end" });
    }
    std::stable_sort(recipe.errors.begin(), recipe.errors.end(),
                     [](const ParseError& a, const ParseError& b) { return a.line < b.line; });
    return recipe;
}

Variables variablesFor(const std::string& recipePath, const std::string& root)
{
    return { { "ROOT", folderText(fs::u8path(root)) },
             { "RECIPE", folderText(fs::u8path(recipePath).parent_path().empty() ? fs::path(".") : fs::u8path(recipePath).parent_path()) } };
}

Recipe load(const std::string& recipePath, const std::string& root)
{
    std::ifstream in(fs::u8path(recipePath), std::ios::binary);
    if (!in) {
        Recipe recipe;
        recipe.errors.push_back({ 0, "Can't read " + recipePath });
        return recipe;
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse(text, variablesFor(recipePath, root));
}

std::string expandRow(const std::string& text, const std::string& id, const std::string& label)
{
    std::string result;
    size_t at = 0;
    while (at < text.size()) {
        if (text.compare(at, rowId.size(), rowId) == 0) {
            result += id;
            at += rowId.size();
        }
        else if (text.compare(at, rowLabel.size(), rowLabel) == 0) {
            result += label;
            at += rowLabel.size();
        }
        else {
            result += text[at++];
        }
    }
    return result;
}

}
