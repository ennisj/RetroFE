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
#include <cstdint>
#include <optional>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// Screens such as Settings and Manage, described as data so that any renderer
// can draw them. A form is a tree of fields; fields read and write values
// through a Model using binding keys like "settings:fullscreen", and buttons
// run named actions. Forms are written in XML:
//
//   <form id="settings" title="Settings">
//     <section label="Display">
//       <toggle label="Fullscreen" bind="settings:fullscreen"/>
//       <text label="Width" bind="settings:horizontal" enabledWhen="!settings:fullscreen"/>
//     </section>
//     <actions>
//       <button label="Save" action="settings.save"/>
//     </actions>
//   </form>
//
// The built-in forms are compiled in; a layout can replace one with
// layouts/<layout>/forms/<id>.xml. Forms are loaded by id when first opened.
//
// Screens open other screens: a link, a row of a results list, or an action's
// Result pushes a form by id with parameters (e.g. id=<game>), and Back
// returns. The form's bindings read them as param:<name>.
namespace Forms
{
    struct PickerBackground { std::uint32_t color; float alpha; };
    PickerBackground pickerBackground(std::uint32_t formColor, float formAlpha,
                                      std::optional<std::uint32_t> color = {}, std::optional<float> alpha = {});

    struct HitRect { float x, y, width, height; int target; };
    int hitTest(const std::vector<HitRect>& rectangles, float x, float y);
    std::pair<float, float> windowToLayout(float x, float y, float windowWidth, float windowHeight,
                                           float layoutWidth, float layoutHeight, int rotation, bool mirror = false,
                                           float offsetX = 0, float offsetY = 0);

    // A screen's parameters, e.g. { "id": "pacman" }
    using Params = std::map<std::string, std::string>;

    enum class FieldType
    {
        Section,   // a titled group of fields
        Actions,   // a row of buttons
        Text,      // single line text
        Folder,    // a folder path, with a picker
        File,      // a file path, with a picker
        Toggle,    // on/off
        Number,    // integer between min and max
        Choice,    // one of a list of options
        List,      // read-only list of values
        Note,      // read-only text
        Button,    // runs an action
        Results,   // selectable rows from the model; Select opens a form for the row
        Link,      // opens another form with the same parameters
        Value,     // read-only label and value, hidden when empty
        Progress,  // read-only progress bar, hidden when empty
        Image      // an image file whose path comes from the model
    };

    // How a status, value or result's detail is drawn: plain, or as good news
    // (successColor), something to look at (warningColor) or something broken
    // (errorColor). Providers say which with Model::severity and Row::severity;
    // a form can fix one for a note with severity="warning".
    enum class Severity { None, Ok, Warning, Error };

    enum class ProgressKind { Hidden, Fraction, Busy };
    struct ProgressValue { ProgressKind kind = ProgressKind::Hidden; float fraction = 0.0f; };
    ProgressValue parseProgress(const std::string& text);

    // "ok", "warning" and "error" in any case; None for anything else
    Severity parseSeverity(const std::string& text);

    struct Field
    {
        FieldType type = FieldType::Note;
        std::string label;
        std::string bind;         // model key the value is read from and written to
        std::string action;       // Button: action to run
        std::string confirm;      // Button: asks this first, e.g. "Delete this game?"; a second Select runs it ({bind:key}: see confirmText)
        std::string hint;         // placeholder shown while empty
        std::string help;         // fixed text shown under the field
        std::string status;       // model key whose value is shown under the field
        std::string enabledWhen;  // model key that must be truthy, or "!key" for falsy
        std::string visibleWhen;  // the same, but the field is hidden rather than greyed out
        std::string defaultValue; // draft: the initial value; settings: the value RetroFE uses when nothing sets it
        std::string options;      // Choice: name of the option source
        std::string filterName;   // File: e.g. "Programs"
        std::string pattern;      // File: e.g. "*.exe;*.bat"
        std::string empty;        // List, Results: text shown when there's nothing in it
        std::string open;         // Link, Results: id of the form to open
        std::string pickFor;      // Link: opens its form as a picker for this binding (see Picker), e.g. emulator:newCore
        bool picks = false;       // File (pick="yes"): on a picker, the file chosen is what it picks, applied at once
        std::string param;        // Results: parameter the chosen row's id is passed as (default "id")
        std::string start;        // Folder, File: model key of a folder the browser opens in when the field is empty, e.g. a slot's media folder
        std::vector<std::string> columns; // Results: column headings
        std::string matching;     // Folder: model key of the extensions ("zip,7z") the browser counts in each folder
        bool picker = false;      // Choice: Select opens a list of options
        bool autoFocus = true;    // autofocus="no": never the row a screen opens on, e.g. a rarely used button listed first
        bool letterJump = false;  // Results (jump="letter"): Left/Right jump to the previous/next first letter instead of a page
        std::string preview;      // model key of a picture (absolute path) shown in a help panel while the field is focused
        Severity severity = Severity::None;  // Note: how it's drawn when the model doesn't say (severity="warning")
        bool live = false;        // Text: the model gets every change while editing, e.g. for a search box
        bool multiline = false;   // Text: several lines, rows high; the value keeps "\n" between them
        bool primary = false;     // Button: saves the values held by this form
        bool pin = true;          // Actions: may be pinned at the bottom of the screen (pin="no": stays in place; see pinnedActions)
        bool panel = false;       // Note: on a page with a help panel, shown there (for rows with no help of their own) rather than in the rows
        int min = 0;
        int max = 0;
        int limit = 200;          // Results: at most this many rows
        int rows = 4;             // Image, multi-line Text: height in rows
        std::vector<Field> children;
    };

    bool primaryHint(const Field& button, bool edited, bool ready);
    // The "Page down: <button>" hint is in the success color when that press does
    // what the screen is for: on a picker, Apply when it can run; else a primary
    // button that can run after an edit (primaryHint)
    bool jumpHintReady(const Field& button, bool edited, bool ready, bool pickerApply);
    std::vector<int> fitHints(const std::vector<float>& widths, const std::vector<int>& priorities, float width, float gap, float reserved = 0.0f);

    struct Form
    {
        std::string id;
        std::string title;
        std::string titleBind;    // model key whose value replaces the title when set
        std::string back;         // the back button's label, when "Back" doesn't say it (see backLabel)
        std::string focus;        // field to focus when opened fresh
        std::string marked;       // as a picker: model key of the row to mark first when it has a value (see Picker)
        std::vector<Field> fields;
    };

    // One row of a Results field. Choosing it opens the field's form with
    // params, plus id as the field's param (default "id") unless params sets
    // that already. A record that needs more than an id to find it passes the
    // rest in params, e.g. a game's collection.
    struct Row
    {
        std::string id;
        std::string label;
        std::string detail;   // shown on the right, e.g. a year or a status
        std::string image;    // optional thumbnail, an absolute path; also shown large in a help panel
        Params params;
        // Drawn like a link (with the layout's link marker at the right), for a
        // row that stands for a screen to go to rather than a record, e.g.
        // "Add a launcher called lr-stella2014", or a system's "Games: 622 games"
        bool link = false;
        std::string action;   // when set, choosing the row runs this action instead of opening the field's form
        Severity severity = Severity::None;   // how detail is drawn, e.g. Warning for "Won't start"
        std::vector<std::string> columns = {};
        // On a screen opened as a picker (see Picker): what choosing this row
        // picks. Select marks the row instead of opening it; rows without one
        // act as they always do (e.g. open a screen to install something first)
        std::string pick = {};
    };

    struct Rows
    {
        std::vector<Row> items;   // at most the limit asked for
        size_t total = 0;         // how many there are in all
        std::string empty;        // optional model-provided empty message
    };

    // A newly opened browser follows the first result until the user navigates.
    inline bool keepBrowserResult(const std::string& form, bool navigated, bool restored)
    {
        return form != "file-browser" || navigated || restored;
    }

    // Where the user was on a form, so returning to it puts them back there
    struct Focus
    {
        int field = -1;        // the focused field's position in the form (see fieldIndex)
        std::string item;      // in a Results field, the focused row (see rowKey)
        float scroll = 0.0f;
    };

    // Values and actions a form is bound to
    class Model
    {
    public:
        virtual ~Model() = default;

        virtual std::string get(const std::string& key) = 0;
        virtual void set(const std::string& key, const std::string& value) = 0;

        // How get(key)'s text should be drawn when it's shown as a status, a
        // value or a note: e.g. Warning for a link status "Won't start". Asked
        // whenever the screen is rebuilt, so keep it as cheap as get().
        virtual Severity severity(const std::string& key) { (void)key; return Severity::None; }

        // A field's default attribute; what it means depends on the binding
        virtual void setDefault(const std::string& key, const std::string& value) = 0;

        // Values of a List field
        virtual std::vector<std::string> list(const std::string& key) = 0;

        // Rows of a Results field, at most limit of them. Called whenever the
        // screen is rebuilt, so keep it quick (e.g. cache by search text).
        virtual Rows rows(const std::string& key, size_t limit) { (void)key; (void)limit; return {}; }

        // Changes when values changed by themselves (not through set or an
        // action), so a screen shows them straight away. Screens also refresh
        // a few times a second regardless.
        virtual unsigned generation() { return 0; }

        // (value, label) pairs for a Choice field's option source
        virtual std::vector<std::pair<std::string, std::string>> options(const std::string& source) = 0;

        // Why an action can't run right now, or "" if it can
        virtual std::string actionProblem(const std::string& action) = 0;

        struct Result
        {
            bool ok = false;
            std::string message;

            // Nothing happened (cancelled, undone, nothing to do): the
            // message is shown in the neutral style (infoColor) rather than
            // as a success or an error, whatever ok says (see statusKind)
            bool info = false;

            // RetroFE has to reload to show the change: the manager closes and
            // RetroFE reloads now. For a reload when it is safe, providers call Services::requestReload. With open set,
            // Manage opens again on that form (with params) once RetroFE is
            // back, showing the message there.
            bool reload = false;


            // After success, go to another screen: open pushes that form with
            // params, plus the current screen's when keepParams (params win);
            // back returns to the previous screen. The message is shown on
            // the screen it ends up on. A link opens with keepParams, a
            // results row without it, so a row always opens its own record.
            // replace with open shows that form in place of the current
            // screen (e.g. what an add form added), so Back skips the form.
            std::string open;
            Params params;
            bool keepParams = false;
            bool back = false;
            bool replace = false;

            // After success, the next input the user presses (a key, a
            // joystick button, hat or axis, a game controller button or
            // axis) is captured instead of moving around the screen: its
            // controls.conf token (Control/InputToken.h) is set() on the
            // binding capture, then the action captureAction runs and its
            // result is handled like any other. Nothing pressed within a few
            // seconds, or an input held down for two, cancels (every input
            // can be captured, Back's included, so it can't be the way out).
            std::string capture;
            std::string captureAction;

            // After success, a value picked for a field of the screen this
            // one was opened from (the file browser): the manager returns
            // past every screen of the current form and sets the binding
            // pickFor to pick there, as typing it would (not saved). The
            // message is shown there.
            std::string pick;
            std::string pickFor;
        };
        virtual Result runAction(const std::string& action) = 0;
    };

    // A screen opened to pick a value for a field of the screen under it: its
    // params name the binding (pickFor=emulator:newCore) and, set by the
    // manager when it opens the screen unless the opener does, the value that
    // binding had then (pickValue). Select on a results row with a pick value
    // marks it; Apply gives the binding the marked value back on the screen
    // under it; Back (labelled Cancel) leaves it as it was. The mark starts on
    // the row of the value it has, or on marked when that's given (the form's
    // marked=, e.g. the emulator just installed from it). Free of drawing, so
    // both renderers share it.
    class Picker
    {
    public:
        void open(const std::string& pickFor, const std::string& current, const std::string& marked = {})
        {
            pickFor_ = pickFor;
            current_ = current;
            marked_ = marked.empty() ? current : marked;
        }
        void close() { *this = Picker(); }
        bool active() const { return !pickFor_.empty(); }
        const std::string& pickFor() const { return pickFor_; }

        // Select on a row: marks it when it has a pick value (true); false
        // when it hasn't, and the row acts as it would anywhere else
        bool mark(const std::string& pick);
        bool isMarked(const std::string& pick) const { return active() && !pick.empty() && pick == marked_; }
        const std::string& marked() const { return marked_; }

        // Why Apply can't run with these rows shown (their pick values): no
        // row shown is marked, or the marked one is the value it has already.
        // "" when it can.
        std::string applyProblem(const std::vector<std::string>& shown) const;

        // What Apply asks the manager to do (Result::pickFor and pick)
        Model::Result apply() const;

        // Text typed (or entered in ImGui) into a pick="yes" file field: the
        // file it picks, applied as one chosen in the file browser is (Apply's
        // result, with that pick). Nothing when this isn't a picker, the field
        // doesn't pick or nothing was typed: then the field just takes the text.
        std::optional<Model::Result> typed(const Field& field, const std::string& text) const;

    private:
        std::string pickFor_;
        std::string current_;
        std::string marked_;
    };

    // The label of the back button that ends a screen's bar: the form's back
    // attribute when it has one; else Cancel when leaving drops something
    // (unsaved edits the leave warning would ask about, or a picker's mark),
    // Close when leaving closes Manage, and Back otherwise
    std::string backLabel(const std::string& formBack, bool drops, bool closes);

    // The title row's path, "Manage > Launchers > Add a launcher": which of
    // the screens under the current one (crumbs, oldest first, as widths)
    // fit in width with the title after them, separator (" > ") apart. Crumbs
    // go from the left first, "... > " (ellipsis wide, then a separator) in
    // their place; then that goes too and the title is cut short last.
    struct CrumbFit
    {
        size_t first = 0;        // the first crumb shown; crumbs.size() for none
        bool ellipsis = false;   // "... > " before it
        float title = 0.0f;      // the width the title gets
    };
    CrumbFit fitCrumbs(const std::vector<float>& crumbs, float title, float separator, float ellipsis, float width);

    // How a status message is shown: a success (statusColor), a neutral
    // note when nothing happened or for a prompt (infoColor), an error (errorColor)
    enum class StatusKind { Success, Info, Error };
    inline StatusKind statusKind(const Model::Result& result)
    {
        return result.info ? StatusKind::Info : result.ok ? StatusKind::Success : StatusKind::Error;
    }

    // A button with confirm="...": the first Select arms it, a second one runs
    // it; anything else in between disarms it
    class Confirm
    {
    public:
        // Select on a button: true when its action should run now
        bool select(const Field& button)
        {
            if (button.confirm.empty() || armed_ == &button) {
                armed_ = nullptr;
                return true;
            }
            armed_ = &button;
            return false;
        }
        void cancel() { armed_ = nullptr; }
        const Field* armed() const { return armed_; }

    private:
        const Field* armed_ = nullptr;
    };

    // The question a button with confirm="..." asks, as it's shown: each
    // {bind:key} in it is replaced by the model's value for key, read each
    // time the question is shown, e.g. confirm="Download {bind:download:name}
    // from {bind:download:source}?". Other text, braces included, stays as written.
    std::string confirmText(const Field& button, Model& model);

    // "yes", "true", "on" and "1" in any case
    bool isTruthy(const std::string& value);

    // Fields are numbered in document order, sections' children included,
    // so a focus can be remembered without pointers. -1 / nullptr when not found.
    int fieldIndex(const Form& form, const Field* field);
    const Field* fieldAt(const Form& form, int index);

    // Whether field is the one key names: its action, bind or open is key
    // (e.g. "game.launch", "settings:layout", "controls"). findField is the
    // first such field in document order, or nullptr.
    bool fieldMatches(const Field& field, const std::string& key);
    int initialFocusIndex(const std::vector<const Field*>& fields, const std::vector<bool>& focusable, const std::string& key, int restored);
    const Field* findField(const Form& form, const std::string& key);

    // What a Results field says when it isn't showing every row, e.g.
    // "Showing 200 of 5,312. Refine the search to see the rest.", or ""
    std::string rowsNote(const Rows& rows);

    // The parameters a row of a Results field opens its form with: the row's
    // params, and its id as the field's param unless they set that already.
    // Nothing comes from the current screen, so a row always opens its own record.
    Params rowParams(const Field& results, const Row& row);

    // Identifies a row within its list, for keeping it focused: its id and params
    std::string rowKey(const Row& row);


    // The parameters of the screen result opens, from a screen with current ones
    Params openParams(const Params& current, const Model::Result& result);

    // Whether a field's enabledWhen condition holds
    bool isEnabled(const Field& field, Model& model);

    // Whether a field's visibleWhen condition holds; hidden fields aren't shown at all
    bool isVisible(const Field& field, Model& model);

    // What a note shows: its value, or with bind the model's text. A note
    // with nothing to say ("") isn't shown.
    std::string noteText(const Field& field, Model& model);

    // How a note is drawn: what the model says for its bind, else its severity attribute
    Severity noteSeverity(const Field& field, Model& model);

    // The <actions> blocks a renderer may pin at the bottom of the screen, so
    // Save and the like stay in view however long the form is: the form's
    // first top-level <actions> and any that follow it straight after, in
    // order (e.g. Save / Reset, then Put back the original). None when the
    // first one says pin="no". Blocks inside sections are never pinned.
    std::vector<const Field*> pinnedActions(const Form& form);

    // The form's title: the model's value for its bind attribute, if any, or its title
    std::string title(const Form& form, Model& model);

    // Parses form XML. Returns nullptr and sets error if it isn't a valid form.
    std::unique_ptr<Form> parse(const std::string& xml, std::string& error);

    // XML of a built-in form, or nullptr (see BuiltinForms.cpp)
    const char* builtinForm(const std::string& id);

    // Ids of every built-in form
    std::vector<std::string> builtinFormIds();

    // The layout's version of a form if it has one, otherwise the built-in one
    std::unique_ptr<Form> load(const std::string& id, const std::string& layoutName);

    // Passes every field's default attribute to the model
    void applyDefaults(const Form& form, Model& model);

    // --- For renderers ---------------------------------------------------------

    // Text that fits in width, as measured by measure: the text itself, or as
    // much of its start as fits followed by "...". Whole UTF-8 characters are
    // kept and spaces before the "..." dropped; "" when not even "..." fits.
    std::string ellipsize(const std::string& text, float width, const std::function<float(const std::string&)>& measure);

    // Text split into lines no wider than width: at spaces, and within a word
    // (at a whole character) only when the word alone is too wide, e.g. a long
    // path. Each line of the text starts a new line; an empty one stays empty.
    std::vector<std::string> confirmationLines(const std::string& question, float width, const std::function<float(const std::string&)>& measure);
    std::vector<std::string> wrapText(const std::string& text, float width, const std::function<float(const std::string&)>& measure);

    // How a row of width is shared between a label on the left and a detail on
    // the right, gap apart, given the width each needs. Both get what they need
    // when they fit; otherwise the detail gets what the label leaves, but at
    // most what it needs and at least maxDetailShare of the row, and the label
    // the rest (to be ellipsized).
    // Scroll by whole rows, clamped to the last page.
    inline bool canActivate(bool enabled, const std::string& problem) { return enabled && problem.empty(); }
    float scrollRows(float scroll, int direction, int rows, float rowHeight, float visibleHeight);

    std::vector<float> columnWidths(float label, const std::vector<float>& values, float width, float gap);

    struct RowSplit
    {
        float label = 0.0f;
        float detail = 0.0f;   // 0 when there's no detail
    };
    RowSplit splitRow(float labelNeeds, float detailNeeds, float width, float gap, float maxDetailShare = 0.45f);

    // Where focus goes when the focused field has gone (e.g. a button that hid
    // itself once pressed). targets[i] says whether row i can take focus;
    // Guarded rows can (e.g. a file field, whose Select opens a picker) but
    // shouldn't get it by themselves. Prefers the row at previous, then the
    // nearest one above it, then below; a Guarded row only when there's no
    // other. -1 when nothing can take focus.
    enum class FocusTarget { None, Free, Guarded };
    int refocusIndex(const std::vector<FocusTarget>& targets, int previous);

    // What a row can be when focus has to move because the focused field went
    // away (e.g. after an action). Guarded: a file or folder field (Select opens
    // a picker); a button that asks for confirmation (destructive); a button
    // that wasn't shown before (wasShown false), which after an action is
    // usually its undo ("Show this game again" after Hide), so a second Select
    // from someone still pressing it does nothing.
    FocusTarget refocusTarget(const Field* field, bool focusable, bool wasShown);

    // Letter jump in a list (RetroFE's letterUp / letterDown): from row
    // current, the first row of the next group of labels starting with the
    // same letter (direction +1), or of the previous group (-1). Letters
    // ignore case; digits and other characters count as one group. Stays at
    // current when there's no group that way.
    int letterJump(const std::vector<std::string>& labels, int current, int direction);

    // --- Rows, scrolling and the pinned action bar ---------------------------

    // What scrolling needs to know about a row of a drawn form
    struct RowShape
    {
        bool focusable = false;
        bool header = false;     // a section header: kept in view with the row under it
        bool attached = false;   // part of the row above: a note under a field, a multi-line field's further lines
    };

    // The scroll (from the top) that keeps rows[focus] in view in a list
    // visibleHeight high, starting from scroll: with the headers above it and
    // the rows attached under it; at the first focusable row everything above
    // it, at the last everything below it. Whole rows at the top when that
    // still shows the focused one; never past the end (rounded up to a whole
    // row, leaving a gap under the last). focus -1 (e.g. focus is in a pinned
    // action bar, which isn't part of the list) only keeps scroll in range.
    float scrollToShow(const std::vector<RowShape>& rows, int focus, float scroll, float rowHeight, float visibleHeight);

    // Focus moving among a form's rows and its pinned action bar of barSize
    // buttons, with Up / Down (direction -1 / +1). current is the focused row,
    // or -1 when the bar has focus (inBar) or nothing has. From the rows,
    // focus goes to the next row that can take it, then on into the bar (Down
    // past the last row, Up past the first), then round. From the bar, Up
    // goes back to returnRow (where it came from) or else the last row, and
    // Down to the first row.
    struct FocusMove
    {
        int row = -1;        // the row now focused, or -1
        bool bar = false;    // the bar has focus
    };
    // A vanished bar button may hand focus only to a previously shown, safe
    // button; otherwise return to the rows, preferring the previous link.
    // No focusable rows remain: a safe bar button, else the guarded target.
    int refocusBarFallback(const std::vector<FocusTarget>& buttons, int target);
    FocusMove refocusBar(const std::vector<FocusTarget>& rows, int returnRow, FocusTarget replacement);

    FocusMove moveFocus(const std::vector<bool>& focusable, int current, bool inBar, int barSize, int direction, int returnRow = -1);
    // Up and Down inside the bar: the next button that takes focus that way
    // (Down from Save reaches Close), or -1 past its end, where moveFocus goes on
    int nextBarButton(const std::vector<bool>& enabled, int current, int direction);

    // The jump control (pageDown) from the rows: into the bar if there's one,
    // else a page further down (pageRows rows) at the nearest row that can
    // take focus. back (pageUp) from the bar: to returnRow, else the last
    // row; from the rows, a page up.
    struct PickerGeometry { float top; float height; int visible; };
    PickerGeometry pickerGeometry(float top, float available, float rowHeight, int count, float fieldTop);
    int pickerScroll(int selected, int top, int count, int visible);
    int resultsPageTarget(int current, int first, int last, int pageRows, bool back);

    FocusMove jumpFocus(const std::vector<bool>& focusable, int current, bool inBar, int barSize, bool back, int pageRows, int returnRow = -1);

    // Which of the bar's buttons a jump lands on: the first that's ready (can
    // run now, and doesn't ask to confirm, so a jump never lands on Delete),
    // else the first. -1 when there are none.
    int barTarget(const std::vector<bool>& ready);

    // The same for a whole bar (FormWidget's), each button as below: on a picker,
    // Apply, even while it can't run, so its hint says why ("Choose one first.");
    // else barTarget among the buttons that take focus, the back button only
    // when it's the only one. -1 when none can.
    struct BarButtonState
    {
        bool focusable = true;   // enabledWhen holds
        bool ready = true;       // can run now, and doesn't ask to confirm
        bool back = false;       // the back button at the bar's end
        bool apply = false;      // a picker's Apply
    };
    int barJumpTarget(const std::vector<BarButtonState>& bar);

    // Where a bar's buttons go: left to right, gap apart, each as wide as it
    // asks, starting a new line when the next one doesn't fit in width (one
    // wider than width gets a line to itself, cut to width).
    struct BarSlot
    {
        float x = 0.0f;
        float width = 0.0f;
        int line = 0;
    };
    std::vector<BarSlot> layoutBar(const std::vector<float>& widths, float width, float gap);

    // Height of the bar, including each wrapped confirmation line.
    float barHeight(int buttonLines, size_t questionLines, float rowHeight, float gapAbove);

    // Whether a form id is one of patterns (a layout's forms="settings control*"):
    // the same id, or one starting with what comes before a trailing *. No
    // patterns match every id.
    bool matchesFormId(const std::vector<std::string>& patterns, const std::string& id);

    // A layout attribute's color, "rrggbb" or "#rrggbb" in hex: false (rgb
    // untouched) for anything else, e.g. "red" or "fff"
    bool parseColor(const std::string& text, unsigned char rgb[3]);

    // A layout attribute's number, e.g. "0.85" or "40": false (value untouched)
    // for anything else, e.g. "" or "half"
    bool parseNumber(const std::string& text, float& value);

    // --- Editing text --------------------------------------------------------------

    // Text being edited and where the cursor is: a byte offset, always at the
    // start of a UTF-8 character. Editing starts with it at the end.
    struct TextEdit
    {
        std::string text;
        size_t cursor = 0;

        void set(const std::string& value) { text = value; cursor = text.size(); }
        void insert(const std::string& typed);   // at the cursor, which moves past it
        void backspace();                        // the character before the cursor
        void erase();                            // the character at the cursor (Delete)
        void left();
        void right();
        void home() { cursor = 0; }              // the start of the text (a one-line field's Home)
        void end() { cursor = text.size(); }     // and its end
    };

    // The byte offset of the next / previous UTF-8 character
    size_t nextCharacter(const std::string& text, size_t position);
    size_t previousCharacter(const std::string& text, size_t position);

    // A multi-line text as drawn: lines no wider than width, each the bytes
    // [start, end) of the text. A line breaks after a run of spaces (they stay
    // at its end), within a word only when the word alone is too wide, and at
    // every '\n' (which belongs to neither line). There's always at least one
    // line: an empty text, or one that ends in '\n', ends with an empty line.
    struct TextLine
    {
        size_t start = 0;
        size_t end = 0;
    };
    std::vector<TextLine> layoutLines(const std::string& text, float width,
                                      const std::function<float(const std::string&)>& measure);

    // The line a cursor is drawn on: where a line wraps, the start of the next one
    size_t lineAt(const std::vector<TextLine>& lines, size_t cursor);

    // Where the cursor goes on Up (direction -1) or Down (+1): the line above
    // or below, as near the same x as it allows; from the first line up to the
    // start of the text, from the last down to its end
    size_t moveCursorVertically(const std::string& text, const std::vector<TextLine>& lines, size_t cursor, int direction,
                                const std::function<float(const std::string&)>& measure);

    // Home and End: the start or end of the cursor's line (before the space
    // where a line wraps, so the cursor stays on it)
    size_t lineHome(const std::vector<TextLine>& lines, size_t cursor);
    size_t lineEnd(const std::string& text, const std::vector<TextLine>& lines, size_t cursor);
}
