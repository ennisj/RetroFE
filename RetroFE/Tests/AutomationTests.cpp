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

// Setup recipes (Source/Automation): the parser, the runner on a fake
// Target with the test's own clock (nothing sleeps), and the shipped
// Starter recipe run headless through Manage's model on an empty root, with
// RetroArch and its cores served by a fake Http.

#include "TestSupport.h"
#include "DownloadFakes.h"
#include "SevenZipWriter.h"
#include "StarterFixtures.h"
#include "../Source/Automation/Recipe.h"
#include "../Source/Automation/Runner.h"
#include "../Source/Automation/Session.h"
#include "../Source/Database/Configuration.h"
#include "../Source/Downloads/Emulators.h"
#include "../Source/Downloads/Hash.h"
#include "../Source/Downloads/Service.h"
#include "../Source/Library/Edits.h"
#include "../Source/Library/Indexer.h"
#include "../Source/Manager/Downloads/DownloadProvider.h"
#include "../Source/Manager/Emulators/EmulatorProvider.h"
#include "../Source/Manager/ManagerModel.h"
#include "../Source/Manager/Systems/SystemProvider.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace Test;
using Automation::State;
using Clock = Automation::Runner::Clock;

namespace
{
    bool contains(const std::string& text, const std::string& part)
    {
        return text.find(part) != std::string::npos;
    }

    std::vector<std::string> lines(const std::string& text)
    {
        std::vector<std::string> result;
        std::string line;
        for (char c : text) {
            if (c == '\n') {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                result.push_back(line);
                line.clear();
            }
            else {
                line += c;
            }
        }
        if (!line.empty()) result.push_back(line);
        return result;
    }

    std::string lastLine(const std::string& text)
    {
        std::vector<std::string> all = lines(text);
        while (!all.empty() && all.back().empty()) all.pop_back();
        return all.empty() ? "" : all.back();
    }

    std::string joined(const std::vector<std::string>& values)
    {
        std::string result;
        for (size_t i = 0; i < values.size(); i++) result += (i ? "|" : "") + values[i];
        return result;
    }

    std::string errorsOf(const Automation::Recipe& recipe)
    {
        std::string result;
        for (const Automation::ParseError& error : recipe.errors) {
            result += (result.empty() ? "" : "; ") + std::to_string(error.line) + ": " + error.message;
        }
        return result;
    }

    Clock::duration seconds(double value)
    {
        return std::chrono::round<Clock::duration>(std::chrono::duration<double>(value));
    }

    // Manage as the runner sees it, written down: what was opened, set and run
    class FakeTarget : public Automation::Target
    {
    public:
        std::map<std::string, std::string> values;
        std::map<std::string, std::vector<Forms::Row>> rowSets;
        std::map<std::string, std::string> problems;
        std::map<std::string, Forms::Model::Result> results;   // anything else succeeds, saying "Did <action>"
        std::vector<std::pair<std::string, std::string>> shown; // notes()
        std::function<bool()> busy;
        std::function<void(const std::string& form)> onOpen;
        std::vector<std::string> calls;

        std::string open(const std::string& form, const Forms::Params& params) override
        {
            if (form == "nowhere") return "There's no screen called nowhere.";
            std::string call = "open " + form;
            for (const auto& [name, value] : params) call += " " + name + "=" + value;
            calls.push_back(call);
            values["param:id"] = params.count("id") ? params.at("id") : "";
            if (onOpen) onOpen(form);
            return "";
        }

        void set(const std::string& key, const std::string& value) override
        {
            calls.push_back("set " + key + "=" + value);
            values[key] = value;
        }

        std::string get(const std::string& key) override
        {
            auto found = values.find(key);
            return found != values.end() ? found->second : "";
        }

        Forms::Rows rows(const std::string& key, size_t limit) override
        {
            Forms::Rows result;
            const std::vector<Forms::Row>& all = rowSets[key];
            for (size_t i = 0; i < all.size() && i < limit; i++) result.items.push_back(all[i]);
            result.total = all.size();
            return result;
        }

        std::string actionProblem(const std::string& action) override
        {
            auto found = problems.find(action);
            return found != problems.end() ? found->second : "";
        }

        Forms::Model::Result runAction(const std::string& action) override
        {
            calls.push_back("action " + action);
            auto found = results.find(action);
            if (found != results.end()) return found->second;
            Forms::Model::Result result;
            result.ok = true;
            result.message = "Did " + action;
            return result;
        }

        bool backgroundWork() override { return busy && busy(); }

        std::vector<std::pair<std::string, std::string>> notes() override { return shown; }
    };

    Forms::Row row(const std::string& id, const std::string& label)
    {
        Forms::Row result;
        result.id = id;
        result.label = label;
        return result;
    }

    // A runner of text as <folder>/test.txt, reporting to <folder>/report.txt
    std::unique_ptr<Automation::Runner> start(FakeTarget& target, const std::string& text, const std::string& folder,
                                              Clock::duration delay = Clock::duration::zero())
    {
        Automation::Runner::Options options;
        options.recipePath = folder + "/test.txt";
        options.root = folder;
        options.reportPath = folder + "/report.txt";
        options.stepDelay = delay;
        Automation::Recipe recipe = Automation::parse(text, Automation::variablesFor(options.recipePath, folder));
        return std::make_unique<Automation::Runner>(target, std::move(recipe), options);
    }

    // advance() until it's done, the clock moving on by tick each time
    State runToEnd(Automation::Runner& runner, Clock::time_point& now, Clock::duration tick = Clock::duration::zero())
    {
        for (int i = 0; i < 100000 && !runner.done(); i++) {
            runner.advance(now);
            now += tick;
        }
        return runner.state();
    }

    const Clock::time_point t0 = Clock::time_point() + std::chrono::hours(1);

    // The Starter's cores, with their info files as RetroArch ships them
    struct Core
    {
        std::string core, name, system, extensions;
    };

    const std::vector<Core>& starterCores()
    {
        static const std::vector<Core> cores = {
            { "fceumm", "FCEUmm", "Nintendo Entertainment System", "fds|nes|unf|unif" },
            { "genesis_plus_gx", "Genesis Plus GX", "Sega 8/16-bit (Various)", "mdx|md|smd|gen|bin|cue|iso|chd|bms|sms|gg|sg|68k|sgd|m3u" },
            { "mame2003_plus", "MAME 2003-Plus", "Arcade (various)", "zip" },
        };
        return cores;
    }

    std::string crcHex(const std::string& content)
    {
        Downloads::Crc32 crc;
        crc.update(content.data(), content.size());
        char text[9] = "";
        std::snprintf(text, sizeof(text), "%08x", static_cast<unsigned>(crc.value()));
        return text;
    }

    std::string releasesUrl(const std::string& repo)
    {
        return "https://api.github.com/repos/" + repo + "/releases?per_page=30";
    }

    // The downloads' platform for a while (the Starter is set up on Windows)
    struct OnPlatform
    {
        Downloads::Platform before;
        explicit OnPlatform(Downloads::Platform platform) : before(Downloads::platform()) { Downloads::usePlatform(platform); }
        ~OnPlatform() { Downloads::usePlatform(before); }
    };
}

static Test::Suite automation("automation", [] {

    // --- The parser ---------------------------------------------------------------------------

    run("automation parser: every step, with its arguments", [] {
        const std::string text =
            "open download-core core=fceumm\n"                          // 1
            "set system:addName Nintendo Entertainment System\n"        // 2
            "action download.install\n"                                 // 3
            "wait\n"                                                    // 4
            "wait 30\n"                                                 // 5
            "wait-for download:running no\n"                            // 6
            "expect download:isInstalled yes\n"                         // 7
            "expect-contains download:message is installed\n"           // 8
            "timeout 120\n"                                             // 9
            "pause 0.5\n"                                               // 10
            "log Cores next\n"                                          // 11
            "section The cores\n"                                       // 12
            "on-error continue\n"                                       // 13
            "each system:search 5\n"                                    // 14
            "  if system:hasGames yes\n"                                // 15
            "  end\n"                                                   // 16
            "  if-not system:hasGames yes\n"                            // 17
            "  end\n"                                                   // 18
            "end\n";                                                    // 19
        Automation::Recipe recipe = Automation::parse(text, {});
        check(recipe.errors.empty(), "no errors: " + errorsOf(recipe));
        const std::vector<Automation::Step>& steps = recipe.steps;
        check(steps.size() == 14, "14 steps at the top: " + std::to_string(steps.size()));
        checkEqual(std::to_string(recipe.stepCount), "16", "16 steps in all");
        if (steps.size() != 14) return;
        const std::vector<std::string> expected = {
            "open:download-core|core=fceumm", "set:system:addName|Nintendo Entertainment System", "action:download.install",
            "wait:", "wait:30", "wait-for:download:running|no", "expect:download:isInstalled|yes",
            "expect-contains:download:message|is installed", "timeout:120", "pause:0.5", "log:Cores next",
            "section:The cores", "on-error:continue", "each:system:search|5",
        };
        for (size_t i = 0; i < steps.size(); i++) {
            checkEqual(steps[i].command + ":" + joined(steps[i].args), expected[i], "line " + std::to_string(i + 1));
            checkEqual(std::to_string(steps[i].line), std::to_string(i + 1), "its line number");
            checkEqual(std::to_string(steps[i].number), std::to_string(i + 1), "its number");
        }
        const Automation::Step& each = steps[13];
        check(each.body.size() == 2 && each.body[0].command == "if" && each.body[1].command == "if-not", "each holds if and if-not");
        if (each.body.size() == 2) {
            checkEqual(joined(each.body[0].args), "system:hasGames|yes", "if's key and value");
            check(each.body[0].line == 15 && each.body[0].number == 15 && each.body[1].line == 17 && each.body[1].number == 16,
                  "lines and numbers inside a block");
            check(each.body[0].body.empty() && each.body[1].body.empty(), "empty bodies");
        }
        checkEqual(steps[1].text, "set system:addName Nintendo Entertainment System", "the step's text");
    });

    run("automation parser: quotes, rest-of-line values, comments and line endings", [] {
        const std::string text =
            "\xEF\xBB\xBF# A comment first, after Notepad's byte order mark\r\n"   // 1
            "open system-add-games \"id=Sega Genesis\" x=\"a b\" empty=\r\n"         // 2
            "\r\n"                                                                  // 3
            "    # an indented comment\r\n"                                         // 4
            "set game:query   \"Bill & Ted's\" Excellent  \r\n"                      // 5
            "\tlog\r\n"                                                             // 6
            "expect-contains system:importMessage Copied 12 games into\r\n"         // 7
            "action \"system.copyGames\"\n";                                         // 8
        Automation::Recipe recipe = Automation::parse(text, {});
        check(recipe.errors.empty(), "no errors: " + errorsOf(recipe));
        check(recipe.steps.size() == 5, "five steps: " + std::to_string(recipe.steps.size()));
        if (recipe.steps.size() != 5) return;
        checkEqual(joined(recipe.steps[0].args), "system-add-games|id=Sega Genesis|x=a b|empty=", "quoted words keep their spaces, lose their quotes");
        checkEqual(std::to_string(recipe.steps[0].line), "2", "line numbers count blank lines and comments");
        checkEqual(joined(recipe.steps[1].args), "game:query|\"Bill & Ted's\" Excellent", "set's value: the rest of the line, trimmed, quotes kept");
        checkEqual(joined(recipe.steps[2].args), "", "log with nothing to say");
        checkEqual(joined(recipe.steps[3].args), "system:importMessage|Copied 12 games into", "expect-contains' text");
        checkEqual(joined(recipe.steps[4].args), "system.copyGames", "a quoted action");
        checkEqual(recipe.steps[1].text, "set game:query   \"Bill & Ted's\" Excellent", "the text, trimmed, no carriage return");
    });

    run("automation parser: variables", [] {
        const Automation::Variables variables = { { "ROOT", "/my root" }, { "RECIPE", "/recipes" } };
        const std::string text =
            "set a ${ROOT}/x and ${RECIPE}\n"           // 1
            "open f path=${ROOT}/a \"b=${RECIPE} c\"\n"  // 2
            "each list\n"                               // 3
            "  set b:${row.id} ${row.label} (${row.id})\n"   // 4
            "  each ${row.id}:children\n"               // 5
            "  end\n"                                   // 6
            "end\n";                                    // 7
        Automation::Recipe recipe = Automation::parse(text, variables);
        check(recipe.errors.empty(), "no errors: " + errorsOf(recipe));
        if (recipe.steps.size() != 3) return;
        checkEqual(joined(recipe.steps[0].args), "a|/my root/x and /recipes", "expanded in a value");
        checkEqual(recipe.steps[0].text, "set a /my root/x and /recipes", "and in the text");
        checkEqual(joined(recipe.steps[1].args), "f|path=/my root/a|b=/recipes c", "expanded after splitting: a space in the root stays in its word");
        const Automation::Step& each = recipe.steps[2];
        if (each.body.size() != 2) return;
        checkEqual(joined(each.body[0].args), "b:${row.id}|${row.label} (${row.id})", "row variables kept until the row is known");
        checkEqual(Automation::expandRow(each.body[0].args[1], "nes", "NES"), "NES (nes)", "expandRow");
        checkEqual(Automation::expandRow("${row.id}", "${row.label}", "x"), "${row.label}", "one pass: a value's own ${...} stays");
        checkEqual(joined(each.body[1].args), "${row.id}:children", "a nested each's key may use the row");

        Automation::Recipe bad = Automation::parse(
            "set a ${row.id}\n"         // 1
            "set b ${HOME}\n"           // 2
            "set c ${ROOT\n"            // 3
            "if-not d ${row.label}\n"   // 4
            "end\n", variables);
        check(bad.errors.size() == 4, "four errors: " + errorsOf(bad));
        if (bad.errors.size() != 4) return;
        check(bad.errors[0].line == 1 && contains(bad.errors[0].message, "${row.id} is only known inside each"), "a row outside each: " + bad.errors[0].message);
        check(bad.errors[1].line == 2 && contains(bad.errors[1].message, "Unknown variable ${HOME}"), "unknown: " + bad.errors[1].message);
        check(bad.errors[2].line == 3 && contains(bad.errors[2].message, "isn't closed"), "unclosed: " + bad.errors[2].message);
        check(bad.errors[3].line == 4 && contains(bad.errors[3].message, "${row.label}"), "if isn't each: " + bad.errors[3].message);
    });

    run("automation parser: errors, every one with its line", [] {
        const std::string text =
            "frobnicate now\n"       // 1
            "action\n"               // 2
            "action a b\n"           // 3
            "set k\n"                // 4
            "wait 1 2\n"             // 5
            "wait soon\n"            // 6
            "timeout\n"              // 7
            "pause -1\n"             // 8
            "on-error maybe\n"       // 9
            "section\n"              // 10
            "open\n"                 // 11
            "open f bad\n"           // 12
            "open f \"id=x\n"        // 13
            "expect k\n"             // 14
            "wait-for\n"             // 15
            "if k\n"                 // 16
            "end\n";                 // 17
        Automation::Recipe recipe = Automation::parse(text, {});
        check(recipe.errors.size() == 16, "one error on each of lines 1-16: " + errorsOf(recipe));
        for (size_t i = 0; i < recipe.errors.size() && i < 16; i++) {
            checkEqual(std::to_string(recipe.errors[i].line), std::to_string(i + 1), "error " + std::to_string(i + 1) + ": " + recipe.errors[i].message);
        }
        if (recipe.errors.size() == 16) {
            checkEqual(recipe.errors[0].message, "Unknown step \"frobnicate\"", "unknown step");
            checkEqual(recipe.errors[3].message, "set takes a key and a value", "set without a value");
            checkEqual(recipe.errors[5].message, "\"soon\" isn't a number of seconds", "not a number");
            checkEqual(recipe.errors[8].message, "on-error takes stop or continue", "on-error");
            checkEqual(recipe.errors[11].message, "open's parameters are NAME=VALUE, not \"bad\"", "a parameter without =");
            checkEqual(recipe.errors[12].message, "A quote isn't closed", "an unclosed quote");
        }

        Automation::Recipe blocks = Automation::parse(
            "each k 0\n"     // 1
            "end\n"          // 2
            "each k x\n"     // 3
            "end x\n"        // 4
            "end\n"          // 5
            "if a b\n"       // 6
            "each\n"         // 7
            "end\n"          // 8
            "if-not c\n", {});  // 9
        std::vector<size_t> where;
        for (const auto& error : blocks.errors) where.push_back(error.line);
        check(where == std::vector<size_t>({ 1, 3, 4, 5, 6, 7, 9, 9 }), "block errors at 1, 3, 4, 5, 6, 7, 9, 9: " + errorsOf(blocks));
        if (blocks.errors.size() == 8) {
            checkEqual(blocks.errors[0].message, "\"0\" isn't a limit (a whole number above 0)", "a zero limit");
            checkEqual(blocks.errors[2].message, "end takes nothing", "end with words");
            checkEqual(blocks.errors[3].message, "end without each, if or if-not", "an end too many");
            checkEqual(blocks.errors[4].message, "if has no end", "a block left open, at its own line");
            checkEqual(blocks.errors[6].message, "if-not takes a key and a value", "if-not without a value");
            checkEqual(blocks.errors[7].message, "if-not has no end", "and left open");
        }
    });

    run("automation parser: blocks nest", [] {
        Automation::Recipe recipe = Automation::parse(
            "each a\n"
            "  if b c\n"
            "    if-not d e\n"
            "      log deep\n"
            "    end\n"
            "  end\n"
            "  log after\n"
            "end\n"
            "log last\n", {});
        check(recipe.errors.empty(), "no errors: " + errorsOf(recipe));
        check(recipe.steps.size() == 2 && recipe.steps[0].body.size() == 2 && recipe.steps[0].body[0].body.size() == 1
              && recipe.steps[0].body[0].body[0].body.size() == 1, "each > if > if-not > log, then log after, then log last");
        if (recipe.steps.size() == 2 && recipe.steps[0].body.size() == 2 && !recipe.steps[0].body[0].body.empty()
            && !recipe.steps[0].body[0].body[0].body.empty()) {
            checkEqual(joined(recipe.steps[0].body[0].body[0].body[0].args), "deep", "the deepest step");
            checkEqual(joined(recipe.steps[0].body[1].args), "after", "after the inner blocks");
            checkEqual(std::to_string(recipe.steps[1].number), "6", "numbered in file order");
        }
        checkEqual(std::to_string(recipe.stepCount), "6", "six steps");
    });

    run("automation parser: ROOT and RECIPE for a file, and a file that isn't there", [] {
        std::string folder = makeRoot("automation-variables");
        Automation::Variables variables = Automation::variablesFor(folder + "/recipes/starter.txt", folder + "/");
        checkEqual(variables["ROOT"], fs::path(folder).make_preferred().string(), "ROOT: absolute, native, no trailing separator");
        checkEqual(variables["RECIPE"], (fs::path(folder) / "recipes").make_preferred().string(), "RECIPE: the recipe's folder");
        writeFile(folder + "/recipes/starter.txt", "log ${ROOT}\n");
        Automation::Recipe recipe = Automation::load(folder + "/recipes/starter.txt", folder);
        check(recipe.errors.empty() && recipe.steps.size() == 1 && recipe.steps[0].args[0] == variables["ROOT"], "loaded with them: " + errorsOf(recipe));
        Automation::Recipe missing = Automation::load(folder + "/recipes/missing.txt", folder);
        check(missing.errors.size() == 1 && missing.errors[0].line == 0 && contains(missing.errors[0].message, "missing.txt"),
              "a missing file is one error, at line 0: " + errorsOf(missing));
    });

    run("automation parser: capture, and its variable from there on", [] {
        Automation::Recipe recipe = Automation::parse(
            "capture launcher_2 download:launcher\n"
            "set system:addLauncher ${launcher_2}\n"
            "if x y\n"
            "  capture inner k\n"
            "end\n"
            "log ${inner}\n", {});
        check(recipe.errors.empty(), "captured names are known after their capture, blocks too: " + errorsOf(recipe));
        checkEqual(joined(recipe.steps[0].args), "launcher_2|download:launcher", "capture's name and key");
        checkEqual(joined(recipe.steps[1].args), "system:addLauncher|${launcher_2}", "kept for the runner to fill in");

        Automation::Recipe early = Automation::parse("log ${later}\ncapture later k\nlog ${never}\n", {});
        checkEqual(errorsOf(early), "1: Unknown variable ${later}; 3: Unknown variable ${never}", "a use before its capture in the file");
        const std::vector<std::pair<std::string, std::string>> bad = {
            { "capture ROOT k\n", "1: ${ROOT} is set by RetroFE, so it can't be captured" },
            { "capture RECIPE k\n", "1: ${RECIPE} is set by RetroFE, so it can't be captured" },
            { "capture row.id k\n", "1: capture takes a name (letters, digits and _) and a key" },
            { "capture a-b k\n", "1: capture takes a name (letters, digits and _) and a key" },
            { "capture name\n", "1: capture takes a name (letters, digits and _) and a key" },
            { "capture name k extra\n", "1: capture takes a name (letters, digits and _) and a key" },
        };
        for (const auto& [text, error] : bad) {
            checkEqual(errorsOf(Automation::parse(text, {})), error, text);
        }
        Automation::Recipe withRoot = Automation::parse("capture ROOT k\n", { { "ROOT", "/r" } });
        check(!withRoot.errors.empty(), "ROOT with the real variables too");
    });

    run("automation runner: capture reads a binding into a variable for later steps", [] {
        std::string folder = makeRoot("automation-capture");
        FakeTarget target;
        target.values["source"] = "value with ${row.id} and spaces";
        target.rowSets["list"] = { row("a", "A") };
        auto ran = start(target,
            "if never yes\n"                      // 1
            "  capture skipped source\n"          // 2
            "end\n"                               // 3
            "set empty [${skipped}]\n"            // 4
            "capture saved source\n"              // 5
            "set destination ${saved}\n"          // 6
            "each list\n"                         // 7
            "  set ${row.id} ${saved}\n"          // 8
            "end\n"                               // 9
            "set source changed\n"                // 10
            "set after ${saved}\n"                // 11
            "capture saved source\n"              // 12
            "set again ${saved}\n", folder);      // 13
        Clock::time_point now = t0;
        check(runToEnd(*ran, now) == State::Finished && ran->succeeded(), "finished");
        checkEqual(target.get("empty"), "[]", "a capture that didn't run is empty");
        checkEqual(target.get("destination"), "value with ${row.id} and spaces", "the value as read, not expanded again");
        checkEqual(target.get("a"), "value with ${row.id} and spaces", "inside each too");
        checkEqual(target.get("after"), "value with ${row.id} and spaces", "read once, when it ran");
        checkEqual(target.get("again"), "changed", "a second capture replaces it");
        std::string report = readFile(folder + "/report.txt");
        check(contains(report, "Line 5: capture saved source -- OK (0.0 s): \"value with ${row.id} and spaces\""), "the report says what was read: " + report);
    });

    // --- The runner ---------------------------------------------------------------------------

    run("automation runner: steps act on the target, and the report says how each went", [] {
        std::string folder = makeRoot("automation-steps");
        writeFile(folder + "/retrofe/BUILD.txt", "\xEF\xBB\xBF" "feature/management-ui\r\nabc123\r\n");
        FakeTarget target;
        target.values["download:isInstalled"] = "yes";
        target.values["download:message"] = "RetroArch is installed.";
        auto runner = start(target,
            "section Setup\n"                                           // 1
            "open download-core core=fceumm \"name=a b\"\n"             // 2
            "set system:addName Nintendo \"Entertainment\" System\n"    // 3
            "action download.install\n"                                 // 4
            "expect download:isInstalled yes\n"                         // 5
            "expect-contains download:message is installed\n"           // 6
            "log Done with ${ROOT}\n", folder);                         // 7
        checkEqual(runner->recipeName(), "test.txt", "the recipe's name");
        Clock::time_point now = t0;
        check(runToEnd(*runner, now) == State::Finished && runner->succeeded(), "finished, nothing failed");
        check(target.calls == std::vector<std::string>({ "open download-core core=fceumm name=a b",
                                                         "set system:addName=Nintendo \"Entertainment\" System",
                                                         "action download.install" }), "opened, set and ran: " + joined(target.calls));
        checkEqual(std::to_string(runner->stepsRun()), "7", "seven steps run");
        checkEqual(runner->outcome(), "Finished: 7 steps, 0 failed", "the outcome");

        std::string report = readFile(folder + "/report.txt");
        std::vector<std::string> all = lines(report);
        check(!all.empty() && all[0] == "RetroFE setup recipe report", "a heading");
        for (const std::string& part : { "Recipe: " + folder + "/test.txt", "Root: " + folder, std::string("Started: 20"),
                                         std::string("Build: feature/management-ui"), std::string("Section: Setup"),
                                         std::string("Line 2: open download-core core=fceumm \"name=a b\" -- OK (0.0 s)"),
                                         std::string("Line 4: action download.install -- OK (0.0 s): Did download.install"),
                                         std::string("Line 6: expect-contains download:message is installed -- OK"),
                                         "Log: Done with " + fs::path(folder).make_preferred().string(),
                                         std::string("Section Setup: 6 steps, 0 failed (0.0 s)") }) {
            check(contains(report, part), "the report has \"" + part + "\":\n" + report);
        }
        checkEqual(lastLine(report), "Finished: 7 steps, 0 failed", "its last line");
        check(!contains(report, "Line 1:") && !contains(report, "Line 7:"), "section and log write their own lines");
        check(runner->advance(now) == State::Finished && target.calls.size() == 3, "a finished runner does nothing more");
    });

    run("automation runner: problems, failed actions and expectations fail their steps", [] {
        std::string folder = makeRoot("automation-failures");
        FakeTarget target;
        target.problems["download.install"] = "Install RetroArch first.";
        Forms::Model::Result full;
        full.message = "There isn't enough space.";
        target.results["download.update"] = full;
        target.results["download.remove"] = Forms::Model::Result();
        target.values["k"] = "no";
        target.values["download:message"] = "Something went wrong: 404";
        target.shown = { { "download:message", "Something went wrong: 404" }, { "download:checkStatus", "Checked" } };
        auto runner = start(target,
            "on-error continue\n"                   // 1
            "section A\n"                           // 2
            "action download.install\n"             // 3
            "set a:skipped yes\n"                   // 4
            "section B\n"                           // 5
            "action download.update\n"              // 6
            "section C\n"                           // 7
            "action download.remove\n"              // 8
            "section D\n"                           // 9
            "expect k yes\n"                        // 10
            "section E\n"                           // 11
            "expect-contains download:message installed\n"   // 12
            "section F\n"                           // 13
            "set f:ran yes\n", folder);             // 14
        Clock::time_point now = t0;
        check(runToEnd(*runner, now) == State::Finished, "finished: on-error continue");
        check(!runner->succeeded(), "but not a success");
        checkEqual(std::to_string(runner->failures()), "5", "five failures");
        checkEqual(target.get("a:skipped"), "", "the rest of a failed section is skipped");
        checkEqual(target.get("f:ran"), "yes", "the next section runs");
        check(std::count(target.calls.begin(), target.calls.end(), "action download.install") == 0, "an action with a problem isn't run");
        std::string report = readFile(folder + "/report.txt");
        for (const std::string part : {
                 "Line 3: action download.install -- FAILED (0.0 s): Install RetroArch first.",
                 "Line 6: action download.update -- FAILED (0.0 s): There isn't enough space.",
                 "Line 8: action download.remove -- FAILED (0.0 s): It didn't run, and Manage gave no reason",
                 "Line 10: expect k yes -- FAILED (0.0 s): k is \"no\", not \"yes\"",
                 "Line 12: expect-contains download:message installed -- FAILED (0.0 s): download:message is \"Something went wrong: 404\", without \"installed\"",
                 "    download:message = Something went wrong: 404\n    download:checkStatus = Checked",
                 "Section A: 1 step, 1 failed", "Section F: 1 step, 0 failed" }) {
            check(contains(report, part), "the report has \"" + part + "\":\n" + report);
        }
        checkEqual(lastLine(report), "Finished: 13 steps, 5 failed", "its last line");
    });

    run("automation runner: on-error stop ends the recipe at the failing line", [] {
        std::string folder = makeRoot("automation-stop-on-error");
        FakeTarget target;
        auto runner = start(target,
            "on-error continue\n"      // 1
            "expect a yes\n"           // 2
            "section Next\n"           // 3
            "on-error stop\n"          // 4
            "expect b yes\n"           // 5
            "set never yes\n", folder); // 6
        Clock::time_point now = t0;
        check(runToEnd(*runner, now) == State::Failed && !runner->succeeded(), "failed");
        checkEqual(runner->outcome(), "Failed at line 5", "at line 5");
        checkEqual(target.get("never"), "", "nothing after it runs");
        std::string report = readFile(folder + "/report.txt");
        check(contains(report, "Section Next: 2 steps, 1 failed"), "the section is summed up: " + report);
        checkEqual(lastLine(report), "Failed at line 5", "the report's last line");

        FakeTarget other;
        auto byDefault = start(other, "expect a yes\nset never yes\n", makeRoot("automation-stop-default"));
        now = t0;
        check(runToEnd(*byDefault, now) == State::Failed && byDefault->outcome() == "Failed at line 1" && other.get("never").empty(),
              "on-error stop is the default");
    });

    run("automation runner: each goes through the rows read when it starts, with if and if-not", [] {
        std::string folder = makeRoot("automation-each");
        FakeTarget target;
        target.rowSets["system:search"] = { row("nes", "NES"), row("md", "Mega Drive"), row("mame", "MAME") };
        target.rowSets["md:games"] = { row("sonic", "Sonic"), row("possum", "Awesome Possum") };
        // Rows added while the loop runs aren't gone through
        target.onOpen = [&](const std::string&) { target.rowSets["system:search"].push_back(row("late", "Late")); };
        auto runner = start(target,
            "each system:search\n"                    // 1
            "  open system id=${row.id}\n"            // 2
            "  if param:id md\n"                      // 3
            "    set picked ${row.label}\n"           // 4
            "    each ${row.id}:games\n"              // 5
            "      set game:${row.id} ${row.label}\n" // 6
            "    end\n"                               // 7
            "  end\n"                                 // 8
            "  if-not param:id md\n"                  // 9
            "    log skipping ${row.label}\n"         // 10
            "  end\n"                                 // 11
            "end\n"                                   // 12
            "each system:search 2\n"                  // 13
            "  set limited:${row.id} yes\n"           // 14
            "end\n"                                   // 15
            "each nothing\n"                          // 16
            "  set inside yes\n"                      // 17
            "end\n"                                   // 18
            "set after yes\n", folder);               // 19
        Clock::time_point now = t0;
        check(runToEnd(*runner, now) == State::Finished && runner->succeeded(), "finished");
        std::vector<std::string> opened;
        for (const std::string& call : target.calls) if (call.rfind("open ", 0) == 0) opened.push_back(call);
        check(opened == std::vector<std::string>({ "open system id=nes", "open system id=md", "open system id=mame" }),
              "each row once, as they were when the loop began: " + joined(opened));
        checkEqual(target.get("picked"), "Mega Drive", "if held for md alone");
        check(target.get("game:sonic") == "Sonic" && target.get("game:possum") == "Awesome Possum", "a nested each has its own rows");
        check(target.get("limited:nes") == "yes" && target.get("limited:md") == "yes" && target.get("limited:mame").empty(), "a limit");
        checkEqual(target.get("inside"), "", "no rows: the body is skipped");
        checkEqual(target.get("after"), "yes", "and the recipe goes on");
        std::string report = readFile(folder + "/report.txt");
        for (const std::string part : { "Line 1: each system:search -- OK (0.0 s): 3 rows", "Log: skipping NES", "Log: skipping MAME",
                                         "Line 3: if param:id md -- OK (0.0 s): no: param:id is \"nes\"",
                                         "Line 3: if param:id md -- OK (0.0 s): yes", "Line 9: if-not param:id md -- OK (0.0 s): yes",
                                         "Line 6: set game:sonic Sonic -- OK", "Line 16: each nothing -- OK (0.0 s): 0 rows" }) {
            check(contains(report, part), "the report has \"" + part + "\":\n" + report);
        }
        check(!contains(report, "skipping Mega Drive"), "if-not skipped md");
    });

    run("automation runner: on-error continue inside each goes on with the next row", [] {
        std::string folder = makeRoot("automation-each-errors");
        FakeTarget target;
        target.rowSets["list"] = { row("a", "A"), row("b", "B"), row("c", "C") };
        target.values = { { "state:a", "ok" }, { "state:b", "bad" }, { "state:c", "ok" } };
        auto runner = start(target,
            "on-error continue\n"
            "each list\n"
            "  if-not skip yes\n"
            "    expect state:${row.id} ok\n"
            "  end\n"
            "  set done:${row.id} yes\n"
            "end\n"
            "set after yes\n", folder);
        Clock::time_point now = t0;
        check(runToEnd(*runner, now) == State::Finished, "finished");
        check(target.get("done:a") == "yes" && target.get("done:b").empty() && target.get("done:c") == "yes", "b's row was left, a's and c's done");
        checkEqual(target.get("after"), "yes", "the recipe went on after the loop");
        checkEqual(runner->outcome(), "Finished: 11 steps, 1 failed", "one failure counted");
    });

    run("automation runner: waits and pauses, with the test's own clock", [] {
        std::string folder = makeRoot("automation-waits");
        FakeTarget target;
        Clock::time_point now = t0;
        Clock::time_point busyUntil = t0 + seconds(3);
        target.busy = [&] { return now < busyUntil; };
        auto runner = start(target,
            "wait\n"                      // 1
            "on-error continue\n"         // 2
            "section A\n"                 // 3
            "wait 5\n"                    // 4
            "section B\n"                 // 5
            "timeout 2\n"                 // 6
            "wait-for k done\n"           // 7
            "wait-for k never\n"          // 8
            "section C\n"                 // 9
            "pause 3\n"                   // 10
            "wait\n", folder);            // 11
        check(runner->advance(now) == State::Waiting, "wait: busy");
        now = t0 + seconds(1);
        check(runner->advance(now) == State::Waiting, "still busy after a second");
        now = t0 + seconds(3);
        check(runner->advance(now) == State::Running, "the work is done: on");
        check(runner->advance(now) == State::Running, "on-error continue");
        check(runner->advance(now) == State::Running, "section A");

        busyUntil = t0 + seconds(100);
        check(runner->advance(now) == State::Waiting, "wait 5: busy");
        now = t0 + seconds(7.9);
        check(runner->advance(now) == State::Waiting, "4.9 s in");
        now = t0 + seconds(8);
        check(runner->advance(now) == State::Running && runner->failures() == 1, "5 s: failed");
        busyUntil = now;

        check(runner->advance(now) == State::Running && runner->section() == "B", "on at the next section");
        check(runner->advance(now) == State::Running, "timeout 2");
        check(runner->advance(now) == State::Waiting, "wait-for: not yet");
        target.values["k"] = "done";
        now += seconds(1);
        check(runner->advance(now) == State::Running && runner->failures() == 1, "wait-for: there");
        check(runner->advance(now) == State::Waiting, "wait-for never");
        now += seconds(1.9);
        check(runner->advance(now) == State::Waiting, "1.9 s in");
        now += seconds(0.1);
        check(runner->advance(now) == State::Running && runner->failures() == 2, "2 s, the timeout: failed");

        check(runner->advance(now) == State::Running && runner->section() == "C", "section C");
        check(runner->advance(now) == State::Waiting, "pause");
        now += seconds(2.9);
        check(runner->advance(now) == State::Waiting, "still pausing");
        now += seconds(0.1);
        check(runner->advance(now) == State::Running && runner->failures() == 2, "a pause doesn't fail");

        busyUntil = now + seconds(1000);
        check(runner->advance(now) == State::Waiting, "wait with the default limit");
        now += seconds(599);
        check(runner->advance(now) == State::Waiting, "599 s in");
        now += seconds(1);
        check(runner->advance(now) == State::Finished && runner->failures() == 3, "600 s: failed, and that was the last step");

        std::string report = readFile(folder + "/report.txt");
        for (const std::string part : { "Line 1: wait -- OK (3.0 s)", "Line 4: wait 5 -- FAILED (5.0 s): Still busy after 5.0 s",
                                         "Line 7: wait-for k done -- OK (1.0 s)",
                                         "Line 8: wait-for k never -- FAILED (2.0 s): k is still \"done\" after 2.0 s",
                                         "Line 10: pause 3 -- OK (3.0 s)", "Line 11: wait -- FAILED (600.0 s): Still busy after 600.0 s" }) {
            check(contains(report, part), "the report has \"" + part + "\":\n" + report);
        }
        checkEqual(lastLine(report), "Finished: 11 steps, 3 failed", "the last line");

        FakeTarget idle;
        auto quick = start(idle, "wait\nwait-for k \n", makeRoot("automation-waits-idle"));
        check(quick->recipeName() == "test.txt" && quick->state() == State::Failed, "wait-for needs a value");
        FakeTarget ready;
        ready.values["k"] = "v";
        auto instant = start(ready, "wait\nwait-for k v\nset after yes\n", makeRoot("automation-waits-ready"));
        now = t0;
        check(instant->advance(now) == State::Running && instant->advance(now) == State::Running
              && instant->advance(now) == State::Finished, "nothing to wait for: each wait is over in the advance that starts it");
    });

    run("automation runner: stop() ends it, and the report says so", [] {
        std::string folder = makeRoot("automation-stop");
        FakeTarget target;
        target.busy = [] { return true; };
        auto runner = start(target, "section Downloads\nwait\nset never yes\n", folder);
        Clock::time_point now = t0;
        runner->advance(now);
        check(runner->advance(now) == State::Waiting, "waiting");
        runner->stop();
        check(runner->state() == State::Stopped && !runner->succeeded(), "stopped");
        check(runner->advance(now + seconds(1000)) == State::Stopped, "and stays so");
        checkEqual(target.get("never"), "", "nothing more ran");
        checkEqual(runner->outcome(), "Stopped", "the outcome");
        std::string report = readFile(folder + "/report.txt");
        check(contains(report, "Line 2: wait -- stopped") && contains(report, "Section Downloads: 0 steps, 0 failed"), "the step under way: " + report);
        checkEqual(lastLine(report), "Stopped", "the last line");
        runner->stop();
        checkEqual(lastLine(readFile(folder + "/report.txt")), "Stopped", "stopping twice writes nothing more");
    });

    run("automation runner: the delay between steps, and the report written as it goes", [] {
        std::string folder = makeRoot("automation-delay");
        FakeTarget target;
        auto runner = start(target, "set a 1\nset b 2\nset c 3\n", folder, seconds(1));
        Clock::time_point now = t0;
        check(runner->advance(now) == State::Running && target.get("a") == "1", "the first step at once");
        check(contains(readFile(folder + "/report.txt"), "Line 1: set a 1 -- OK"), "in the report straight away");
        check(runner->advance(now + seconds(0.5)) == State::Waiting && target.get("b").empty(), "half a second: not yet");
        check(runner->advance(now + seconds(1)) == State::Running && target.get("b") == "2", "a second: the next");
        check(runner->advance(now + seconds(1.5)) == State::Waiting, "and a delay again");
        check(runner->advance(now + seconds(2)) == State::Finished && target.get("c") == "3", "the last: finished with it");
    });

    run("automation runner: progress for display", [] {
        std::string folder = makeRoot("automation-progress");
        FakeTarget target;
        target.rowSets["list"] = { row("a", "A"), row("b", "B") };
        auto runner = start(target, "section First\neach list\n  set x ${row.label}\nend\nlog done\n", folder);
        checkEqual(std::to_string(runner->stepCount()), "4", "four steps");
        checkEqual(std::to_string(runner->stepNumber()), "0", "none yet");
        Clock::time_point now = t0;
        runner->advance(now);
        check(runner->stepNumber() == 1 && runner->stepText() == "section First" && runner->section() == "First", "the section");
        runner->advance(now);
        check(runner->stepNumber() == 2 && runner->stepText() == "each list", "the loop");
        runner->advance(now);
        check(runner->stepNumber() == 3 && runner->stepText() == "set x A", "its first row, the row's values in the text");
        runner->advance(now);
        check(runner->stepNumber() == 3 && runner->stepText() == "set x B", "its second");
        runner->advance(now);
        check(runner->stepNumber() == 4 && runner->stepsRun() == 5 && runner->done(), "then the last: five run in all");
    });

    run("automation runner: a recipe with errors runs nothing, and the report lists them", [] {
        std::string folder = makeRoot("automation-errors");
        FakeTarget target;
        auto runner = start(target, "set a 1\nfrobnicate\nset k\n", folder);
        check(runner->state() == State::Failed && runner->done(), "failed before running");
        checkEqual(runner->outcome(), "Failed at line 2", "at the first error");
        check(runner->advance(t0) == State::Failed && target.calls.empty(), "nothing runs");
        std::string report = readFile(folder + "/report.txt");
        check(contains(report, "Line 2: Unknown step \"frobnicate\"\nLine 3: set takes a key and a value\n"), "both errors: " + report);
        checkEqual(lastLine(report), "Failed at line 2", "the last line");

        Automation::Runner::Options options;
        options.recipePath = folder + "/missing.txt";
        options.root = folder;
        options.reportPath = folder + "/missing-report.txt";
        Automation::Runner missing(target, Automation::load(options.recipePath, folder), options);
        check(missing.state() == State::Failed && contains(readFile(options.reportPath), "Can't read"), "a missing recipe");

        FakeTarget empty;
        auto none = start(empty, "# nothing\n", makeRoot("automation-empty"));
        check(none->state() == State::Finished && none->succeeded() && none->outcome() == "Finished: 0 steps, 0 failed", "an empty recipe");
    });

    run("automation runner: opening a screen that isn't there fails", [] {
        std::string folder = makeRoot("automation-open");
        FakeTarget target;
        auto runner = start(target, "open nowhere\n", folder);
        Clock::time_point now = t0;
        check(runToEnd(*runner, now) == State::Failed, "failed");
        check(contains(readFile(folder + "/report.txt"), "Line 1: open nowhere -- FAILED (0.0 s): There's no screen called nowhere."),
              "and says why");
    });

    // --- retrofe --automate: the command line, and the recipes one after another ----------------

    run("automation command line: --automate and --automate-quit, the rest left as it was", [] {
        Automation::CommandLine line = Automation::parseCommandLine({ "retrofe", "-fullscreen", "no", "--automate", "C:\\a b\\starter.txt",
            "--automate-quit", "-automate", "-odd.txt", "-log", "ALL", "--automate=large-systems.txt" });
        checkEqual(line.error, "", "no error");
        checkEqual(joined(line.recipes), "C:\\a b\\starter.txt|-odd.txt|large-systems.txt", "the files in order, whatever they look like");
        check(line.quit, "--automate-quit");
        checkEqual(joined(line.rest), "retrofe|-fullscreen|no|-log|ALL", "the other options, as the settings pairs read them");

        Automation::CommandLine plain = Automation::parseCommandLine({ "retrofe", "-version" });
        check(plain.recipes.empty() && !plain.quit && plain.error.empty() && joined(plain.rest) == "retrofe|-version", "none: as before");
        check(joined(Automation::parseCommandLine({ "retrofe" }).rest) == "retrofe", "no arguments");
        checkEqual(Automation::parseCommandLine({ "retrofe", "--automate" }).error, "--automate needs a recipe file", "no file");
        checkEqual(Automation::parseCommandLine({ "retrofe", "--automate=" }).error, "--automate needs a recipe file", "an empty one");
        checkEqual(Automation::parseCommandLine({ "retrofe", "--automate-quit" }).error, "--automate-quit goes with --automate FILE",
                   "nothing to quit after");
        checkEqual(fs::u8path(Automation::reportPathFor("/r", "/x/y/large-emulators.txt")).generic_u8string(),
                   "/r/automation/large-emulators-report.txt", "<root>/automation/<stem>-report.txt");
    });

    run("automation session: the recipes in order, once Manage is ready, a report each", [] {
        const std::string root = makeRoot("automation-session");
        writeFile(root + "/recipes/first.txt", "set a 1\nsection Second part\nset b 2\n");
        writeFile(root + "/recipes/second.txt", "expect a 1\n");
        FakeTarget target;
        bool busy = true;
        target.busy = [&] { return busy; };
        Automation::Session::Options options;
        options.recipes = { root + "/recipes/first.txt", root + "/recipes/second.txt" };
        options.root = root;
        Automation::Session session(options);
        check(options.stepDelay == std::chrono::milliseconds(400), "0.4 s between steps by default");
        checkEqual(session.progress(), "Automation: getting ready", "before it starts");
        Clock::time_point now = t0;
        session.advance(target, now);
        check(!session.started() && target.calls.empty(), "it waits while Manage reads the library as it opens");
        check(!session.done() && session.exitCode() == Automation::ExitFailed, "not done: not a success yet");
        busy = false;
        session.advance(target, now);
        check(session.started() && session.running() && target.get("a") == "1", "then the first step");
        checkEqual(session.progress(), "Automation: first.txt, step 1 of 3: set a 1", "the line Manage shows");
        session.advance(target, now + seconds(0.3));
        check(target.get("b").empty(), "0.3 s: the next waits");
        for (int i = 0; i < 100 && !session.done(); i++) {
            now += seconds(0.4);
            session.advance(target, now);
            if (target.get("b") == "2" && session.runner() && session.runner()->recipeName() == "second.txt" && !session.done()) {
                check(contains(session.progress(), "Automation: second.txt, ") , "the second recipe: " + session.progress());
            }
        }
        check(session.done() && !session.running(), "done");
        checkEqual(session.outcome(), "Automation finished: 4 steps, no failures", "the outcome");
        check(!session.outcomeIsError() && session.exitCode() == Automation::ExitSucceeded, "exit code 0");
        checkEqual(session.progress(), "", "no line once done");
        checkEqual(lastLine(readFile(root + "/automation/first-report.txt")), "Finished: 3 steps, 0 failed", "first's report");
        checkEqual(lastLine(readFile(root + "/automation/second-report.txt")), "Finished: 1 steps, 0 failed", "second's report");
        session.advance(target, now + seconds(10));
        check(session.done(), "it stays done");
    });

    run("automation session: failures, a stop at a failure, a stop asked for, and a recipe with errors", [] {
        const std::string root = makeRoot("automation-session-outcomes");
        const auto report = [](const std::string& stem) {
            return (fs::path("automation") / (stem + "-report.txt")).make_preferred().u8string();
        };
        writeFile(root + "/continue.txt", "on-error continue\nsection A\nexpect a 2\nsection B\nset c 3\n");
        writeFile(root + "/stop.txt", "set a 1\nexpect a 2\n");
        writeFile(root + "/later.txt", "set later yes\n");
        writeFile(root + "/after.txt", "set after yes\n");
        writeFile(root + "/bad.txt", "set a 1\nfrobnicate\n");
        auto session = [&](std::vector<std::string> recipes) {
            Automation::Session::Options options;
            for (auto& recipe : recipes) recipe = root + "/" + recipe;
            options.recipes = recipes;
            options.root = root;
            options.stepDelay = Clock::duration::zero();
            return std::make_unique<Automation::Session>(options);
        };
        auto drive = [](Automation::Session& session, FakeTarget& target) {
            Clock::time_point now = t0;
            for (int i = 0; i < 1000 && !session.done(); i++) session.advance(target, now);
        };

        FakeTarget target;
        auto failing = session({ "continue.txt", "later.txt" });
        drive(*failing, target);
        checkEqual(failing->outcome(), "Automation finished: 6 steps, 1 failed, see " + report("continue"), "on-error continue: the next runs too");
        check(target.get("c") == "3" && target.get("later") == "yes" && !failing->outcomeIsError() && failing->exitCode() == Automation::ExitFailed, "exit code 1");

        FakeTarget stopped;
        auto stopping = session({ "stop.txt", "after.txt" });
        drive(*stopping, stopped);
        checkEqual(stopping->outcome(), "Automation stopped at stop.txt line 2: a is \"1\", not \"2\". See " + report("stop"),
                   "on-error stop: the failure, where it was");
        check(stopping->outcomeIsError() && stopping->exitCode() == Automation::ExitFailed, "an error, exit code 1");
        check(stopped.get("after").empty() && !fs::exists(root + "/automation/after-report.txt"), "and nothing after it runs");

        FakeTarget waiting;
        auto asked = session({ "later.txt" });
        waiting.busy = [] { return false; };
        writeFile(root + "/long.txt", "section Long\nwait-for never yes\nset after yes\n");
        auto longer = session({ "long.txt", "later.txt" });
        Clock::time_point now = t0;
        for (int i = 0; i < 5; i++) longer->advance(waiting, now);
        check(longer->running(), "waiting for something");
        longer->stop();
        checkEqual(longer->outcome(), "Automation stopped by you at long.txt step 2 of 3. See " + report("long"), "Escape, confirmed");
        check(longer->done() && !longer->outcomeIsError() && longer->exitCode() == Automation::ExitFailed, "exit code 1");
        checkEqual(lastLine(readFile(root + "/automation/long-report.txt")), "Stopped", "the report says so");
        check(waiting.get("after").empty() && waiting.get("later").empty(), "nothing more ran");
        asked->stop();
        check(asked->done() && asked->exitCode() == Automation::ExitFailed && asked->outcome() == "Automation stopped before it started.",
              "stopped before it started: " + asked->outcome());

        FakeTarget untouched;
        auto broken = session({ "later.txt", "bad.txt", "missing.txt" });
        drive(*broken, untouched);
        checkEqual(broken->outcome(), "Automation didn't start: bad.txt, missing.txt have errors, see " + report("bad") + ", " + report("missing"),
                   "every recipe is read first");
        check(broken->outcomeIsError() && broken->exitCode() == Automation::ExitUnreadable, "exit code 2");
        check(untouched.calls.empty(), "and none runs, the good one either");
        check(contains(readFile(root + "/automation/bad-report.txt"), "Line 2: Unknown step \"frobnicate\""), "the errors are in its report");
        check(contains(readFile(root + "/automation/missing-report.txt"), "Can't read"), "and a missing file");
    });

    run("automation: every shipped recipe parses", [] {
        const fs::path folder = (fs::path(RETROFE_FIXTURES_DIR) / ".." / "automation").lexically_normal();
        std::set<std::string> names;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(folder, ec)) {
            if (entry.path().extension() == ".txt") names.insert(entry.path().filename().string());
        }
        for (const std::string name : { "starter.txt", "large-emulators.txt", "large-systems.txt", "ci-smoke.txt" }) {
            check(names.count(name) == 1, name + " is there");
        }
        std::vector<fs::path> recipes;
        for (const std::string& name : names) recipes.push_back(folder / name);
        // make_large_recipe.py's output for the fake share of its tests (test_make_large_recipe.py)
        recipes.push_back((fs::path(RETROFE_FIXTURES_DIR) / ".." / "tests" / "large-systems-fake.txt").lexically_normal());
        for (const fs::path& path : recipes) {
            Automation::Recipe recipe = Automation::load(path.u8string(), makeRoot("automation-shipped"));
            check(recipe.errors.empty() && recipe.stepCount > 5, path.filename().string() + " parses: " + errorsOf(recipe));
        }
    });

    // --- ci-smoke.txt, headless -----------------------------------------------------------------

    // Scripts/test-build/automation/ci-smoke.txt, which the Windows CI runs in
    // the real window, on the install screens.py's setup kind makes: a bare
    // root with the fake RetroArch (Windows names: the recipe is Windows-only),
    // its core and info file, and the stand-in games in <root>/downloads
    run("automation: ci-smoke.txt sets up a system from the first-setup hand-over", [] {
        const std::string base = makeRoot("automation-ci-smoke");
        const std::string root = base + "/root";
        const std::string retroArch = root + "/emulators/RetroArch";
        writeFile(retroArch + "/retroarch.exe", "program");
        writeFile(retroArch + "/cores/fceumm_libretro.dll", "fceumm");
        writeFile(retroArch + "/info/fceumm_libretro.info",
                  "systemname = \"Nintendo Entertainment System\"\nsupported_extensions = \"fds|nes|unf|unif\"\n");
        for (const std::string& target : StarterFixtures::targets()) {
            if (!target.empty() && target.back() == '/') writeFile(root + "/downloads/" + target + "1.png", target + "1.png");
            else writeFile(root + "/downloads/" + target, target);
        }

        Configuration::absolutePath = root;
        Configuration config;
        Library::ScanOptions scan;
        scan.root = root;
        scan.metadata = false;
        Library::Indexer indexer(scan);
        Library::Editor editor(root);
        ManagerModel model(config);
        Manager::Services services{ config };
        services.library = &indexer;
        services.editor = &editor;
        model.addProvider(std::make_unique<EmulatorProvider>(services));
        model.addProvider(std::make_unique<Manager::SystemProvider>(services, false));
        indexer.rebuild();
        indexer.wait(20000);
        model.refresh();

        const std::string recipePath = (fs::path(RETROFE_FIXTURES_DIR) / ".." / "automation" / "ci-smoke.txt").lexically_normal().string();
        Automation::Recipe recipe = Automation::load(recipePath, root);
        check(recipe.errors.empty(), "it parses: " + errorsOf(recipe));
        std::set<std::string> kinds;
        std::function<void(const std::vector<Automation::Step>&)> collect = [&](const std::vector<Automation::Step>& steps) {
            for (const Automation::Step& step : steps) {
                kinds.insert(step.command);
                collect(step.body);
            }
        };
        collect(recipe.steps);
        for (const std::string kind : { "open", "set", "action", "wait", "expect", "each", "if-not", "capture", "log", "section" }) {
            check(kinds.count(kind) == 1, "it has a " + kind + " step");
        }
        Automation::ModelTarget target(model, &indexer);
        Automation::Runner::Options options;
        options.recipePath = recipePath;
        options.root = root;
        options.reportPath = Automation::reportPathFor(root, recipePath);
        Automation::Runner runner(target, std::move(recipe), options);
        auto until = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        while (!runner.done() && std::chrono::steady_clock::now() < until) {
            model.update(0.01f);
            if (runner.advance(Clock::now()) == State::Waiting) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (!runner.done()) runner.stop();
        const std::string report = readFile(root + "/automation/ci-smoke-report.txt");
        check(runner.succeeded(), "it finished with nothing failed:\n" + report);
        check(contains(report, "Log: Nintendo Entertainment System"), "each went through the systems");
        check(contains(report, "capture suggested system:addExtensions -- OK (") && contains(report, ": \"fds,nes,unf,unif\""),
              "the suggestion captured");
        check(contains(readFile(root + "/collections/Nintendo Entertainment System/settings.conf"), "list.extensions = fds,nes,unf,unif,dat"),
              "and used");
        indexer.wait(20000);
        auto library = indexer.index();
        int nes = library ? library->findCollection("Nintendo Entertainment System") : -1;
        checkEqual(std::to_string(nes >= 0 ? library->collections[static_cast<size_t>(nes)].gameCount : 0), "12", "its games");
    });

    // --- The Starter recipe, headless -----------------------------------------------------------

    // Scripts/test-build/automation/starter.txt on an empty root, as on the PC:
    // RetroArch and the three cores downloaded (a fake Http serves them, with
    // RetroArch's info files as it ships them), a system per core's launcher,
    // and the Starter stand-ins (StarterFixtures.h) copied by Add games from
    // <root>/../fixtures/starter. The downloads use the Windows x64 table, on
    // whatever runs the tests, as the PC does. Then the recipe runs again, as
    // Continue RetroFE-Large.bat does: nothing fails, nothing is made twice.
    run("automation: the Starter recipe sets up an empty root through Manage, and runs again", [] {
        OnPlatform windows(Downloads::Platform::WindowsX64);
        const std::string base = makeRoot("automation-starter");
        const std::string root = base + "/root";
        fs::create_directories(root);
        for (const std::string& target : StarterFixtures::targets()) {
            if (!target.empty() && target.back() == '/') {
                writeFile(base + "/fixtures/starter/" + target + "1.png", target + "1.png");
            }
            else {
                writeFile(base + "/fixtures/starter/" + target, target);
            }
        }

        auto http = std::make_unique<DownloadFakes::ServingHttp>();
        for (const auto& entry : Downloads::emulators()) http->documents[releasesUrl(entry.repo)] = "[]";
        http->documents[releasesUrl("libretro/RetroArch")] = R"([{"tag_name":"v1.22.2"}])";
        std::vector<SevenZipWriter::Entry> retroArch = { { "RetroArch-Win64/retroarch.exe", "program", 0x20 } };
        std::string index;
        for (const Core& core : starterCores()) {
            retroArch.push_back({ "RetroArch-Win64/info/" + core.core + "_libretro.info",
                                  "corename = \"" + core.name + "\"\nsystemname = \"" + core.system + "\"\nsupported_extensions = \""
                                  + core.extensions + "\"\n", 0x20 });
            const std::string library = core.core + " library";
            const std::string zip = base + "/server/" + core.core + ".zip";
            check(DownloadFakes::makeZip(zip, { { core.core + "_libretro.dll", library } }), core.core + ": its zip");
            http->files[Downloads::coreUrl(core.core)] = readFile(zip);
            index += "2026-10-28 " + crcHex(library) + " " + core.core + "_libretro.dll.zip\n";
        }
        http->documents[Downloads::coreIndexUrl] = index;
        const std::string archive = base + "/server/RetroArch.7z";
        check(SevenZipWriter::write(archive, retroArch), "RetroArch's 7z");
        http->files["https://buildbot.libretro.com/stable/1.22.2/windows/x86_64/RetroArch.7z"] = readFile(archive);

        // Manage as ManagerUI makes it, with the sections the recipe uses
        Configuration::absolutePath = root;
        Configuration config;
        Library::ScanOptions scan;
        scan.root = root;
        scan.os = "windows";
        scan.metadata = false;
        Library::Indexer indexer(scan);
        Library::Editor editor(root);
        ManagerModel model(config);
        Manager::Services services{ config };
        services.library = &indexer;
        services.editor = &editor;
        Manager::DownloadProvider::Hooks hooks;
        auto owned = std::make_shared<std::unique_ptr<Downloads::Http>>(std::move(http));
        hooks.http = [owned] { return std::move(*owned); };
        hooks.supported = true;
        hooks.prepare = [](Downloads::Service& service) {
            service.freeSpace = [](const std::string&, uint64_t& available) {
                available = 1ull << 40;
                return true;
            };
        };
        model.addProvider(std::make_unique<Manager::DownloadProvider>(services, hooks));
        model.addProvider(std::make_unique<EmulatorProvider>(services));
        model.addProvider(std::make_unique<Manager::SystemProvider>(services, false));
        indexer.rebuild();
        indexer.wait(20000);
        model.refresh();

        const std::string recipePath = (fs::path(RETROFE_FIXTURES_DIR) / ".." / "automation" / "starter.txt").lexically_normal().string();
        Automation::ModelTarget target(model, &indexer);
        auto runStarter = [&](const std::string& reportPath) {
            Automation::Recipe recipe = Automation::load(recipePath, root);
            check(recipe.errors.empty() && recipe.stepCount > 40, "the shipped recipe parses: " + errorsOf(recipe));
            Automation::Runner::Options options;
            options.recipePath = recipePath;
            options.root = root;
            options.reportPath = reportPath;
            Automation::Runner runner(target, std::move(recipe), options);
            // As ManagerUI does: update the model and advance, once a frame
            auto until = std::chrono::steady_clock::now() + std::chrono::seconds(120);
            while (!runner.done() && std::chrono::steady_clock::now() < until) {
                model.update(0.01f);
                if (runner.advance(Clock::now()) == State::Waiting) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if (!runner.done()) runner.stop();
            const std::string report = readFile(reportPath);
            check(runner.succeeded(), "the recipe finished with nothing failed:\n" + report);
            check(lastLine(report).rfind("Finished: ", 0) == 0 && contains(lastLine(report), " steps, 0 failed"), "its report says so: " + lastLine(report));
            for (const std::string section : { "RetroArch", "Cores", "Systems", "NES games", "Genesis games", "MAME games", "Done" }) {
                check(contains(report, "Section " + section + ": ") && contains(report, "Section: " + section), "the report sums up " + section);
            }
            checkEqual(model.screen().form, "manage", "back on the hub");
            return report;
        };
        const std::string first = runStarter(base + "/starter-report.txt");
        check(contains(first, "action download.install -- OK") && contains(first, "action system.create -- OK"), "the first run installs and adds");

        std::set<std::string> launchers;
        std::error_code ec;
        for (const auto& file : fs::directory_iterator(root + "/launchers.windows", ec)) launchers.insert(file.path().filename().string());
        check(launchers == std::set<std::string>({ "RetroArch FCEUmm.conf", "RetroArch Genesis Plus GX.conf", "RetroArch MAME 2003-Plus.conf" }),
              "three launchers, one per core: " + joined(std::vector<std::string>(launchers.begin(), launchers.end())));
        std::vector<std::string> menu = lines(readFile(root + "/collections/Main/menu.txt"));
        const std::vector<std::pair<std::string, size_t>> systems = { { "Nintendo Entertainment System", 12 }, { "Sega Genesis", 10 }, { "MAME", 10 } };
        indexer.wait(20000);
        auto library = indexer.index();
        for (const auto& [system, games] : systems) {
            check(std::find(menu.begin(), menu.end(), system) != menu.end(), system + " is in the top menu");
            int c = library ? library->findCollection(system) : -1;
            size_t count = c >= 0 ? library->collections[static_cast<size_t>(c)].gameCount : 0;
            checkEqual(std::to_string(count), std::to_string(games), system + ": its games");
        }
        std::string nes = readFile(root + "/collections/Nintendo Entertainment System/settings.conf");
        check(contains(nes, "list.extensions = fds,nes,unf,unif,dat") && contains(nes, "launcher = RetroArch FCEUmm"),
              "NES: dat added, and its core's launcher: " + nes);
        check(fs::exists(root + "/collections/Nintendo Entertainment System/roms/Little Lancelot (NES Rom Hack).dat"), "so Little Lancelot was copied");
        check(fs::exists(root + "/collections/Nintendo Entertainment System/medium_artwork/logo/Addams Family, The (USA).png"), "with artwork");

        std::set<std::string> collections;
        for (const auto& folder : fs::directory_iterator(root + "/collections", ec)) collections.insert(folder.path().filename().string());

        // Again on what it set up: everything there is skipped, and the games are all there already
        const std::string second = runStarter(base + "/starter-again-report.txt");
        check(!contains(second, "action download.install") && !contains(second, "action system.create"),
              "nothing installed or added again:\n" + second);
        check(contains(second, "if-not download:isInstalled yes -- OK") && contains(second, "no: download:isInstalled is \"yes\""),
              "RetroArch and the cores were seen installed");
        check(contains(second, "if-not system:addNameTaken yes -- OK") && contains(second, "no: system:addNameTaken is \"yes\""),
              "the systems were seen there");
        check(contains(second, "action system.copyGames -- OK") && contains(second, "expect system:importComplete yes -- OK"),
              "Add games ran, and every game was there");
        std::set<std::string> again;
        for (const auto& file : fs::directory_iterator(root + "/launchers.windows", ec)) again.insert(file.path().filename().string());
        check(again == launchers, "the same three launchers");
        std::vector<std::string> menuAgain = lines(readFile(root + "/collections/Main/menu.txt"));
        indexer.wait(20000);
        library = indexer.index();
        for (const auto& [system, games] : systems) {
            checkEqual(std::to_string(std::count(menuAgain.begin(), menuAgain.end(), system)), "1", system + " is in the top menu once");
            int c = library ? library->findCollection(system) : -1;
            size_t count = c >= 0 ? library->collections[static_cast<size_t>(c)].gameCount : 0;
            checkEqual(std::to_string(count), std::to_string(games), system + ": the same games");
        }
        std::set<std::string> collectionsAgain;
        for (const auto& folder : fs::directory_iterator(root + "/collections", ec)) collectionsAgain.insert(folder.path().filename().string());
        check(collectionsAgain == collections, "no collection added: " + joined(std::vector<std::string>(collectionsAgain.begin(), collectionsAgain.end())));

        // The bindings the second run went by
        check(target.open("system-add", {}).empty(), "Add a system");
        target.set("system:addName", "Sega Genesis");
        checkEqual(target.get("system:addNameTaken"), "yes", "a system's name is taken");
        target.set("system:addName", "Sega Saturn");
        checkEqual(target.get("system:addNameTaken"), "no", "another isn't");
        check(target.open("system-add-games", { { "id", "Sega Genesis" } }).empty(), "Add games");
        checkEqual(target.get("system:importComplete"), "", "nothing copied on this screen yet");
    });
});
