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

// The renderer-independent parts of drawing forms: cutting text short,
// wrapping it, sharing a row, where focus goes, and noticing replaced pictures

#include "TestSupport.h"
#include "../Source/Forms/Form.h"
#include "../Source/Manager/Navigator.h"
#include "../Source/Utility/FileStamp.h"
#include <chrono>
#include <filesystem>

using Test::check;
using Test::checkEqual;
using Test::run;

namespace
{
    // Every character 10 units wide, a UTF-8 character counting once
    float measure(const std::string& text)
    {
        float width = 0.0f;
        for (char c : text) {
            if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
                width += 10.0f;
            }
        }
        return width;
    }

    std::string joined(const std::vector<std::string>& lines)
    {
        std::string all;
        for (const std::string& line : lines) {
            all += (all.empty() ? "" : "|") + line;
        }
        return all;
    }
}

static Test::Suite renderingSuite("rendering", [] {
    using Forms::FocusTarget;

    run("picker background defaults", [] {
        auto explicitStyle = Forms::pickerBackground(0xabcdef, 0.0f, 0x123456, 0.7f);
        check(explicitStyle.color == 0x123456 && explicitStyle.alpha == 0.7f, "layout values win");
        auto transparent = Forms::pickerBackground(0xabcdef, 0.0f);
        check(transparent.color == 0x101820 && transparent.alpha == 0.96f, "transparent form uses fallback");
        auto opaque = Forms::pickerBackground(0xabcdef, 0.9f);
        check(opaque.color == 0xabcdef && opaque.alpha == 0.96f, "opaque form uses its color");
        auto partial = Forms::pickerBackground(0xabcdef, 0.0f, {}, 0.5f);
        check(partial.color == 0x101820 && partial.alpha == 0.5f, "attributes default independently");
    });

    run("picker scrolling and results paging", [] {
        auto geometry = Forms::pickerGeometry(10, 100, 20, 3, 10);
        check(geometry.top == 30 && geometry.height == 60 && geometry.visible == 3, "picker below field");
        check(Forms::pickerGeometry(10, 100, 20, 20, 50).visible == 5, "picker limited to available rows");
        check(Forms::pickerGeometry(10, 100, 20, 0, 50).visible == 0, "empty picker geometry");
        check(Forms::pickerGeometry(10, 100, 20, 3, 90).top == 30, "picker above field");
        check(!Forms::canActivate(false, "") && !Forms::canActivate(true, "blocked") && Forms::canActivate(true, ""), "disabled and problem fields cannot activate");
        check(Forms::scrollRows(100, -3, 24, 20, 100) == 40, "wheel up three rows");
        check(Forms::scrollRows(0, 3, 24, 20, 100) == 60, "wheel down three rows");
        check(Forms::pickerScroll(9, 0, 12, 4) == 6, "selection scrolls down into view");
        check(Forms::pickerScroll(1, 6, 12, 4) == 1, "selection scrolls up into view");
        check(Forms::pickerScroll(0, 5, 0, 4) == 0, "empty picker");
        check(Forms::resultsPageTarget(5, 2, 12, 4, false) == 9, "middle page down");
        check(Forms::resultsPageTarget(10, 2, 12, 4, false) == 12, "last page reaches last row");
        check(Forms::resultsPageTarget(12, 2, 12, 4, false) == -1, "last row falls through");
        check(Forms::resultsPageTarget(5, 2, 12, 4, true) == 2, "page up clamps to first");
        check(Forms::resultsPageTarget(2, 2, 12, 4, true) == -1, "first row falls through");
        check(Forms::resultsPageTarget(1, 2, 12, 4, false) == -1, "outside list falls through");
    });
    run("picker attribute parses", [] {
        std::string error;
        auto form = Forms::parse(R"(<form id="t"><choice bind="x" picker="yes"/><choice bind="y"/></form>)", error);
        check(form && form->fields.size() == 2 && form->fields[0].picker && !form->fields[1].picker, "picker is opt in");
    });

    run("initial form focus and restoration", [] {
        std::string error;
        auto form = Forms::parse(Forms::builtinForm("emulator-new"), error);
        check(form != nullptr, "launcher form parses");
        if (!form) return;
        checkEqual(form->focus, "emulator:newName", "focus attribute parses");
        const Forms::Field* link = Forms::findField(*form, "download-emulators");
        const Forms::Field* name = Forms::findField(*form, "emulator:newName");
        check(link && name, "launcher link and name exist");
        std::vector<const Forms::Field*> rows = { link, name };
        check(Forms::initialFocusIndex(rows, { true, true }, form->focus, -1) == 1, "fresh launcher focuses Name");
        Navigator nav;
        nav.open("emulator-new");
        Forms::Focus leaving;
        leaving.field = Forms::fieldIndex(*form, link);
        nav.push("download-emulators", {}, leaving);
        check(nav.back(), "Back returns to launcher");
        check(nav.current() && Forms::fieldAt(*form, nav.current()->focus.field) == link, "Back restores the download link");
        check(Forms::initialFocusIndex(rows, { true, true }, form->focus, 0) == 0, "saved focus overrides the preference");
        check(Forms::initialFocusIndex(rows, { true, false }, form->focus, -1) == 0, "hidden Name falls back to the first row");
    });

    run("browser results follow the first row until navigation", [] {
        const std::vector<std::string> grown = { "RetroFE", "C:", "D:" };
        auto focused = [&](bool navigated) {
            const std::string previous = navigated ? "D:" : "C:";
            for (const auto& item : grown) {
                if (!Forms::keepBrowserResult("file-browser", navigated, false) || item == previous) return item;
            }
            return std::string();
        };
        checkEqual(focused(false), "RetroFE", "growth without input focuses the first place");
        checkEqual(focused(true), "D:", "growth after Down keeps the chosen place");
        check(Forms::keepBrowserResult("file-browser", false, true), "returning restores the saved row");
        check(Forms::keepBrowserResult("other", false, false), "other forms keep their row");
    });

    run("ellipsize keeps text that fits", [] {
        checkEqual(Forms::ellipsize("Own file", 80.0f, measure), "Own file", "exactly as wide");
        checkEqual(Forms::ellipsize("", 0.0f, measure), "", "empty");
    });

    run("ellipsize cuts at a whole character and adds ...", [] {
        checkEqual(Forms::ellipsize("mystery.zip", 100.0f, measure), "mystery...", "7 letters and the dots");
        checkEqual(Forms::ellipsize("caf\xc3\xa9 au lait", 70.0f, measure), "caf\xc3\xa9...", "an accented letter isn't split");
        checkEqual(Forms::ellipsize("Two words", 70.0f, measure), "Two...", "no space before the dots");
        checkEqual(Forms::ellipsize("Missing", 30.0f, measure), "...", "only the dots fit");
        checkEqual(Forms::ellipsize("Missing", 20.0f, measure), "", "not even the dots fit");
    });

    run("ellipsize and wrapText cope with text that isn't UTF-8", [] {
        // e.g. Latin-1 metadata: bytes that look like stray UTF-8 continuation bytes
        auto bytes = [](const std::string& s) { return 10.0f * static_cast<float>(s.size()); };
        checkEqual(Forms::ellipsize("caf\xe9 cr\xe8me", 60.0f, bytes), "caf...", "Latin-1 accents count as characters");
        checkEqual(Forms::ellipsize("\x80\x81\x82\x83", 30.0f, bytes), "...", "only continuation bytes: just the dots");
        checkEqual(Forms::ellipsize("\x80\x81\x82\x83", 40.0f, bytes), "\x80\x81\x82\x83", "fits as it is");
        check(!Forms::wrapText("\x80\x81\x82\x83 \x84\x85", 30.0f, bytes).empty(), "wrapping finishes");
    });

    run("parseColor takes six hex digits, with or without #", [] {
        unsigned char rgb[3] = { 1, 2, 3 };
        check(Forms::parseColor("75c8f7", rgb) && rgb[0] == 0x75 && rgb[1] == 0xc8 && rgb[2] == 0xf7, "rrggbb");
        check(Forms::parseColor("#FF0000", rgb) && rgb[0] == 255 && rgb[1] == 0 && rgb[2] == 0, "#RRGGBB");
        rgb[0] = 9;
        check(!Forms::parseColor("red", rgb) && rgb[0] == 9, "a name is refused, the color untouched");
        check(!Forms::parseColor("fff", rgb), "three digits");
        check(!Forms::parseColor("#ff00zz", rgb), "not hex");
        check(!Forms::parseColor("", rgb), "empty");
    });

    run("parseNumber takes numbers only", [] {
        float value = 7.0f;
        check(Forms::parseNumber("0.85", value) && value == 0.85f, "a fraction");
        check(Forms::parseNumber(" 40 ", value) && value == 40.0f, "spaces around");
        check(Forms::parseNumber("-2", value) && value == -2.0f, "negative");
        value = 7.0f;
        check(!Forms::parseNumber("half", value) && value == 7.0f, "a word is refused, the value untouched");
        check(!Forms::parseNumber("12px", value), "a unit");
        check(!Forms::parseNumber("", value), "empty");
    });

    run("confirmation lines grow the pinned bar", [] {
        auto shortQuestion = Forms::wrapText("Continue?", 100.0f, measure);
        auto longQuestion = Forms::confirmationLines("Download this emulator and install it now?", 100.0f, measure);
        check(!longQuestion.empty() && longQuestion.front().front() != '!', "confirmation has no error prefix");
        for (const auto& line : longQuestion) check(measure(line) <= 100.0f, "confirmation fits bar width");
        check(shortQuestion.size() == 1, "short question uses one line");
        check(longQuestion.size() > 1, "long question wraps");
        float base = Forms::barHeight(2, 0, 20.0f, 5.0f);
        check(Forms::barHeight(2, shortQuestion.size(), 20.0f, 5.0f) == base + 20.0f, "short question adds one row");
        check(Forms::barHeight(2, longQuestion.size(), 20.0f, 5.0f) == base + longQuestion.size() * 20.0f, "each wrapped line adds a row");
    });

    run("wrapText breaks at spaces, and inside words too long for a line", [] {
        checkEqual(joined(Forms::wrapText("one two three", 70.0f, measure)), "one two|three", "at spaces");
        checkEqual(joined(Forms::wrapText("C:\\Games\\Arcade\\roms", 60.0f, measure)), "C:\\Gam|es\\Arc|ade\\ro|ms", "a long path");
        checkEqual(joined(Forms::wrapText("Set in C:\\a\\very\\long", 60.0f, measure)), "Set in|C:\\a\\v|ery\\lo|ng", "a long word after a short one");
        checkEqual(joined(Forms::wrapText("first\n\nthird\n", 100.0f, measure)), "first||third", "lines and an empty one; not the final newline");
        check(Forms::wrapText("", 100.0f, measure).empty(), "nothing for empty text");
        checkEqual(joined(Forms::wrapText("\xc3\xa9\xc3\xa9\xc3\xa9", 20.0f, measure)), "\xc3\xa9\xc3\xa9|\xc3\xa9", "whole UTF-8 characters");
    });

    run("splitRow gives label and detail what they need when they fit", [] {
        Forms::RowSplit split = Forms::splitRow(200.0f, 100.0f, 1000.0f, 20.0f);
        check(split.detail == 100.0f, "detail as wide as it is");
        check(split.label == 880.0f, "label gets the rest");
        split = Forms::splitRow(200.0f, 0.0f, 1000.0f, 20.0f);
        check(split.detail == 0.0f && split.label == 1000.0f, "no detail: the label gets the whole row, no gap");
    });

    run("splitRow shares a crowded row", [] {
        // A long label and a long detail: the detail gets its share, the label the rest
        Forms::RowSplit split = Forms::splitRow(900.0f, 800.0f, 1020.0f, 20.0f, 0.45f);
        check(split.detail == 450.0f, "detail capped at 45% of the room");
        check(split.label == 550.0f, "label gets the rest");
        // A short label lets the detail have more than its share
        split = Forms::splitRow(300.0f, 800.0f, 1020.0f, 20.0f, 0.45f);
        check(split.detail == 700.0f, "detail takes what the label leaves");
        check(split.label == 300.0f, "the label still fits");
        // A long label with a short detail: the detail is never cut
        split = Forms::splitRow(2000.0f, 80.0f, 1020.0f, 20.0f, 0.45f);
        check(split.detail == 80.0f, "a short detail is whole");
        check(split.label == 920.0f, "the label is cut instead");
    });

    run("refocusIndex stays put, then goes up, then down", [] {
        std::vector<FocusTarget> rows = { FocusTarget::Free, FocusTarget::None, FocusTarget::Free, FocusTarget::Free };
        check(Forms::refocusIndex(rows, 2) == 2, "the row now at the same place");
        check(Forms::refocusIndex(rows, 1) == 0, "the nearest above");
        rows = { FocusTarget::None, FocusTarget::None, FocusTarget::Free };
        check(Forms::refocusIndex(rows, 0) == 2, "below when nothing's above");
        check(Forms::refocusIndex(rows, 9) == 2, "past the end counts from the last row");
        check(Forms::refocusIndex({}, 0) == -1, "no rows");
        check(Forms::refocusIndex({ FocusTarget::None }, 0) == -1, "nothing to focus");
    });

    run("refocusIndex avoids a file field when anything else will do", [] {
        // A button above a file field hid itself: focus mustn't land on the file field
        std::vector<FocusTarget> rows = { FocusTarget::Free, FocusTarget::None, FocusTarget::Guarded, FocusTarget::Free };
        check(Forms::refocusIndex(rows, 2) == 0, "up past the file field");
        rows = { FocusTarget::None, FocusTarget::Guarded, FocusTarget::Free };
        check(Forms::refocusIndex(rows, 1) == 2, "down past it when nothing's above");
        rows = { FocusTarget::None, FocusTarget::Guarded };
        check(Forms::refocusIndex(rows, 0) == 1, "the file field when it's all there is");
    });

    run("note-only forms scroll by rows and pages", [] {
        check(Forms::scrollRows(0, 1, 24, 20, 100) == 20, "Down a row");
        check(Forms::scrollRows(20, 5, 24, 20, 100) == 120, "Right a page");
        check(Forms::scrollRows(380, 1, 24, 20, 100) == 380, "last page");
        check(Forms::scrollRows(20, -5, 24, 20, 100) == 0, "first page");
        check(Forms::scrollRows(0, 1, 3, 20, 100) == 0, "short form");
    });

    run("letterJump ignores indentation and uses ASCII groups", [] {
        std::vector<std::string> labels = { "  Alpha", "\tasteroids", " Beta", "\xc3\x89", "\xc3\x81", " 1942", " \t", "Zed" };
        check(Forms::letterJump(labels, 0, 1) == 2, "indented A to B");
        check(Forms::letterJump(labels, 2, 1) == 3, "non-ASCII is #");
        check(Forms::letterJump(labels, 3, 1) == 7, "accents, digits and whitespace share #");
        check(Forms::letterJump(labels, 7, -1) == 3, "back to first #");
    });

    run("letterJump goes to the next or previous letter's first row", [] {
        std::vector<std::string> labels = { "1942", "Alpha", "asteroids", "Beta", "Bomb", "bravo", "Zed" };
        check(Forms::letterJump(labels, 0, 1) == 1, "from the numbers to A");
        check(Forms::letterJump(labels, 1, 1) == 3, "A (any case) to B");
        check(Forms::letterJump(labels, 4, 1) == 6, "from the middle of B to Z");
        check(Forms::letterJump(labels, 6, 1) == 6, "nothing after Z: stays");
        check(Forms::letterJump(labels, 5, -1) == 1, "from the middle of B to the first A");
        check(Forms::letterJump(labels, 3, -1) == 1, "from the first B to the first A");
        check(Forms::letterJump(labels, 2, -1) == 0, "A back to the numbers");
        check(Forms::letterJump(labels, 0, -1) == 0, "nothing before: stays");
        check(Forms::letterJump({}, 0, 1) == 0, "an empty list");
    });

    run("result columns fit and reserve label space", [] {
        auto wide = Forms::columnWidths(100, {40, 60}, 300, 10);
        check(wide.size() == 3 && wide[0] == 120 && wide[1] == 40 && wide[2] == 60, "natural widths");
        auto tight = Forms::columnWidths(200, {100, 100}, 200, 10);
        check(tight.size() == 3 && tight[0] == 80 && tight[1] == 50 && tight[2] == 50, "clamped widths");
    });

    run("Up and Down move along the bar before leaving it", [] {
        // Settings' bar: Save, then Close at its end
        check(Forms::nextBarButton({ true, true }, 0, 1) == 1, "Down from Save reaches Close");
        check(Forms::nextBarButton({ true, true }, 1, 1) == -1, "Down from Close leaves the bar");
        check(Forms::nextBarButton({ true, true }, 1, -1) == 0, "Up from Close is Save");
        check(Forms::nextBarButton({ true, true }, 0, -1) == -1, "Up from Save leaves the bar");
        check(Forms::nextBarButton({ true, false, true }, 0, 1) == 2, "a button that can't take focus is passed over");
        check(Forms::nextBarButton({ true }, -1, 1) == -1, "not in the bar");
    });

    run("a one-line edit moves its cursor: Home, End, left and right", [] {
        Forms::TextEdit edit;
        edit.set("C:\\games");
        edit.home();
        check(edit.cursor == 0, "Home");
        edit.right();
        edit.right();
        edit.right();
        edit.insert("roms\\");
        check(edit.text == "C:\\roms\\games", "typed in the middle: " + edit.text);
        edit.end();
        check(edit.cursor == edit.text.size(), "End");
    });

    run("the back button says what leaving does", [] {
        checkEqual(Forms::backLabel("", false, false), "Back", "a screen under another");
        checkEqual(Forms::backLabel("", false, true), "Close", "the first screen: leaving closes Manage");
        checkEqual(Forms::backLabel("", true, false), "Cancel", "unsaved edits, or a picker's mark");
        checkEqual(Forms::backLabel("", true, true), "Cancel", "dropping something wins over closing");
        checkEqual(Forms::backLabel("Done", true, true), "Done", "the form's back attribute wins");
        std::string error;
        auto form = Forms::parse(R"(<form id="t" title="T" back="Keep these"/>)", error);
        check(form && form->back == "Keep these", "back= parses: " + error);
        form = Forms::parse(R"(<form id="t" title="T"/>)", error);
        check(form && form->back.empty(), "no back= by default");
        form = Forms::parse(Forms::builtinForm("games-filters"), error);
        check(form && form->back == "Done", "the filters apply as they change: Done");
    });

    run("crumbs drop from the left, then the title is cut short", [] {
        // "Manage" 60, "Launchers" 90, the title 120, " > " 30, "..." 30
        const std::vector<float> crumbs = { 60, 90 };
        Forms::CrumbFit fit = Forms::fitCrumbs(crumbs, 120, 30, 30, 400);
        check(fit.first == 0 && !fit.ellipsis && fit.title == 120, "all of it fits");
        fit = Forms::fitCrumbs(crumbs, 120, 30, 30, 330);
        check(fit.first == 0 && !fit.ellipsis && fit.title == 120, "exactly fits");
        fit = Forms::fitCrumbs(crumbs, 120, 30, 30, 300);
        check(fit.first == 1 && fit.ellipsis && fit.title == 120, "the oldest goes, \"... >\" in its place");
        fit = Forms::fitCrumbs(crumbs, 120, 30, 30, 200);
        check(fit.first == 2 && fit.ellipsis && fit.title == 120, "every crumb goes before the title is cut");
        fit = Forms::fitCrumbs(crumbs, 120, 30, 30, 150);
        check(fit.first == 2 && !fit.ellipsis && fit.title == 120, "then \"... >\" goes, leaving the title whole");
        fit = Forms::fitCrumbs(crumbs, 120, 30, 30, 100);
        check(fit.first == 2 && !fit.ellipsis && fit.title == 100, "the title is cut short last");
        fit = Forms::fitCrumbs({}, 120, 30, 30, 50);
        check(fit.first == 0 && !fit.ellipsis && fit.title == 50, "no crumbs: the title as before");
        fit = Forms::fitCrumbs(crumbs, 120, 30, 30, -5);
        check(fit.title == 0, "no room at all");
    });

    run("the screens keep their titles for the crumbs", [] {
        Navigator nav;
        nav.open("manage");
        nav.setTitle("Manage");
        nav.push("emulator", { { "id", "snes" } }, {});
        nav.setTitle("Snes9x");   // a bound title, read while it was shown
        nav.push("emulator-edit", { { "id", "snes" } }, {});
        check(nav.frames().size() == 3 && nav.frames()[0].title == "Manage" && nav.frames()[1].title == "Snes9x",
              "each screen under the current one keeps its title");
        check(nav.frames()[2].title.empty(), "a new screen has none until it's shown");
        nav.replace("emulator-users", {});
        check(nav.current()->title.empty() && nav.frames()[1].title == "Snes9x", "a replaced screen starts afresh");
        check(nav.back() && nav.current()->title == "Snes9x", "Back keeps the titles");
        nav.push("emulator-edit", { { "id", "snes" } }, {});
        nav.setTitle(1, "Snes9x 1.62");   // read again after a reload, the launcher renamed meanwhile
        check(nav.frames()[1].title == "Snes9x 1.62" && nav.current()->title.empty(), "a lower screen's title can be read again");
        nav.setTitle(9, "nothing there");
        check(nav.frames().size() == 3, "past the last screen: nothing happens");
    });

    run("a picker marks a row, and Apply gives back what it marked", [] {
        // A test form opened as a picker for emulator:core: its rows are cores
        // to choose, and one to install another first (no pick: it opens)
        class Cores : public Forms::Model
        {
        public:
            std::string get(const std::string&) override { return ""; }
            void set(const std::string&, const std::string&) override {}
            void setDefault(const std::string&, const std::string&) override {}
            std::vector<std::string> list(const std::string&) override { return {}; }
            Forms::Rows rows(const std::string& key, size_t) override
            {
                Forms::Rows rows;
                if (key != "test:cores") return rows;
                rows.items.resize(3);
                rows.items[0].id = "snes9x";
                rows.items[0].pick = "snes9x_libretro";
                rows.items[1].id = "bsnes";
                rows.items[1].pick = "bsnes_libretro";
                rows.items[2].id = "install";
                rows.items[2].link = true;
                rows.total = 3;
                return rows;
            }
            std::vector<std::pair<std::string, std::string>> options(const std::string&) override { return {}; }
            std::string actionProblem(const std::string&) override { return ""; }
            Result runAction(const std::string&) override { return {}; }
        } model;
        std::string error;
        auto form = Forms::parse(R"(<form id="test-cores" title="Core"><results bind="test:cores" open="test-install"/></form>)", error);
        check(form && form->fields.size() == 1, "the test form parses: " + error);
        if (!form || form->fields.empty()) return;
        std::vector<std::string> shown;
        for (const Forms::Row& row : model.rows(form->fields[0].bind, 200).items) {
            if (!row.pick.empty()) shown.push_back(row.pick);
        }

        Forms::Picker none;
        check(!none.active() && !none.mark("snes9x_libretro"), "not a picker: rows open as before");

        Forms::Picker picker;
        picker.open("emulator:core", "snes9x_libretro");
        check(picker.active() && picker.isMarked("snes9x_libretro"), "the mark starts on the current value's row");
        checkEqual(picker.applyProblem(shown), "That's the one chosen now.", "Apply waits for another choice");
        check(!picker.mark(""), "a row without a pick isn't marked: it opens its screen");
        check(picker.isMarked("snes9x_libretro"), "and the mark stays");
        check(picker.mark("bsnes_libretro") && picker.isMarked("bsnes_libretro") && !picker.isMarked("snes9x_libretro"),
              "Select marks another");
        checkEqual(picker.applyProblem(shown), "", "Apply can run");
        Forms::Model::Result applied = picker.apply();
        check(applied.ok && applied.pickFor == "emulator:core" && applied.pick == "bsnes_libretro",
              "Apply sets the binding to the marked value");
        checkEqual(picker.applyProblem({ "snes9x_libretro" }), "Choose one first.", "a marked row no longer listed can't be applied");
        picker.mark("snes9x_libretro");
        checkEqual(picker.applyProblem(shown), "That's the one chosen now.", "marking the current value again: nothing to apply");

        Forms::Picker fresh;
        fresh.open("emulator:core", "");
        check(!fresh.isMarked("") && fresh.marked().empty(), "nothing chosen yet: nothing marked");
        checkEqual(fresh.applyProblem(shown), "Choose one first.", "Apply waits for a mark");
        fresh.open("emulator:core", "mame_libretro");
        checkEqual(fresh.applyProblem(shown), "Choose one first.", "a current value no row has: nothing marked");
        fresh.close();
        check(!fresh.active(), "closed");

        // The form's marked= says which row to mark first, e.g. the one just installed from it
        Forms::Picker installed;
        installed.open("emulator:core", "snes9x_libretro", "bsnes_libretro");
        check(installed.isMarked("bsnes_libretro") && installed.pickFor() == "emulator:core", "marked where the form says");
        checkEqual(installed.applyProblem(shown), "", "and it can be applied at once");
        installed.open("emulator:core", "snes9x_libretro", "");
        check(installed.isMarked("snes9x_libretro"), "else on the current value");
    });

    run("on a picker, Page Down goes to Apply, and its hint is green only when Apply can run", [] {
        using State = Forms::BarButtonState;
        State check_;   // [Check again, Apply, Cancel] on Download an emulator
        State apply;
        apply.apply = true;
        State back;
        back.back = true;
        check(Forms::barJumpTarget({ check_, apply, back }) == 1, "Apply, not Check again");
        apply.ready = false;   // nothing marked yet: "Choose one first."
        check(Forms::barJumpTarget({ check_, apply, back }) == 1, "also while it can't run, so its hint says why");
        check(Forms::barJumpTarget({ check_, back }) == 0, "not a picker: the first button that can run, as before");
        State confirm;
        confirm.ready = false;   // Delete asks first
        check(Forms::barJumpTarget({ confirm, check_, back }) == 1, "never one that asks to confirm when another can run");
        State hidden;
        hidden.focusable = false;
        check(Forms::barJumpTarget({ hidden, back }) == 1, "the back button only when it's the only one");
        check(Forms::barJumpTarget({ hidden, check_, back }) == 1, "else not the back button");
        check(Forms::barJumpTarget({}) == -1, "no bar");

        Forms::Field applyButton;
        applyButton.type = Forms::FieldType::Button;
        applyButton.label = "Apply";
        applyButton.primary = true;
        check(Forms::jumpHintReady(applyButton, false, true, true), "Apply that can run: green, though nothing was edited");
        check(!Forms::jumpHintReady(applyButton, false, false, true), "Apply that can't: not green");
        Forms::Field save = applyButton;
        save.label = "Save";
        check(!Forms::jumpHintReady(save, false, true, false) && Forms::jumpHintReady(save, true, true, false),
              "Save: green after an edit, as before");
    });

    run("on a picker, a file typed into Add Custom Emulator is picked as a browsed one is", [] {
        std::string error;
        auto form = Forms::parse(R"(<form id="t">
              <file label="Add Custom Emulator" bind="download:customEmulator" pick="yes"/>
              <file label="Program" bind="test:program"/>
            </form>)", error);
        check(form && form->fields.size() == 2, "parses: " + error);
        if (!form || form->fields.size() != 2) return;
        const Forms::Field& custom = form->fields[0];
        const Forms::Field& program = form->fields[1];
        Forms::Picker picker;
        picker.open("emulator:newEmulator", "emulator-retroarch");
        auto typed = picker.typed(custom, "  C:/Emulators/mesen/Mesen.exe ");
        check(typed && typed->ok && typed->pickFor == "emulator:newEmulator" && typed->pick == "C:/Emulators/mesen/Mesen.exe",
              "Apply's result with the typed file: back one screen, and the Emulator row gets it");
        check(!picker.typed(custom, "   "), "nothing typed: nothing picked");
        check(!picker.typed(program, "C:/x.exe"), "a field that doesn't pick just takes the text");
        Forms::Picker none;
        check(!none.typed(custom, "C:/x.exe"), "not a picker: the field takes the text");
    });

    run("a link opens a picker, and a file field can pick for it", [] {
        std::string error;
        auto form = Forms::parse(R"(<form id="t" marked="test:installed">
              <link label="Core" open="cores" pickFor="emulator:newCore"/>
              <file label="Add Custom Core" bind="test:custom" pick="yes"/>
              <file label="Program" bind="test:program"/>
              <text label="Name" bind="test:name" pick="yes"/>
            </form>)", error);
        check(form && form->fields.size() == 4, "parses: " + error);
        if (!form || form->fields.size() != 4) return;
        checkEqual(form->marked, "test:installed", "the form's marked=");
        checkEqual(form->fields[0].pickFor, "emulator:newCore", "a link's pickFor=");
        check(form->fields[1].picks && !form->fields[2].picks, "pick=\"yes\" is opt in");
        check(!form->fields[3].picks, "only on a file field");
        auto launcher = Forms::parse(Forms::builtinForm("emulator-new"), error);
        const Forms::Field* emulator = launcher ? Forms::findField(*launcher, "download-emulators") : nullptr;
        check(emulator && emulator->type == Forms::FieldType::Link && emulator->pickFor == "emulator:newEmulator"
              && emulator->open == "download-emulators", "Add a launcher's Emulator row opens the emulators as a picker");
    });

    run("FileStamp tells when a file was replaced under the same name", [] {
        std::string root = Test::makeRoot("filestamp");
        std::string path = root + "/logo.png";
        check(!FileStamp::of(path).exists, "a missing file");
        Test::writeFile(path, "first picture");
        FileStamp first = FileStamp::of(path);
        check(first.exists, "the file exists");
        check(FileStamp::of(path) == first, "unchanged");
        Test::writeFile(path, "a different, longer picture");
        check(FileStamp::of(path) != first, "new size");
        FileStamp second = FileStamp::of(path);
        // Same size, later write time
        std::filesystem::last_write_time(path, std::filesystem::last_write_time(path) + std::chrono::seconds(5));
        check(FileStamp::of(path) != second, "same size, newer");
    });
});
