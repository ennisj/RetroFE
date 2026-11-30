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

#include "Component.h"
#include "TextureCache.h"
#include "WidgetPainter.h"
#include "../../Forms/Form.h"
#include <SDL2/SDL.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class FontManager;
class Image;

// The <form> layout element: draws a Forms::Form as rows the user moves
// through with RetroFE's controls. Its look comes from the layout:
//
//   <form x="240" y="80" width="800" height="560" fontSize="28" fontColor="dedede"
//         focusColor="ffffff" rowHeight="44" labelWidth="300"
//         focusBackgroundColor="ffffff" focusBackgroundAlpha="0.12" focusImage="images/row.png"
//         backgroundColor="000000" backgroundAlpha="0.85" onText="On" offText="Off"
//         rowDetailColor="9fb4d0" rowDetailAlpha="0.8" linkMarker=">"
//         headerColor="75c8f7" separatorColor="75c8f7" separatorAlpha="0.2"
//         imageBackgroundColor="ffffff" imageBackgroundAlpha="0.06"
//         statusColor="9fe3a6" infoColor="b8c4d0" errorColor="ff9a8a" confirmBackgroundColor="d9442f" confirmBackgroundAlpha="0.3"
//         warningColor="f2c46d" successColor="9fe3a6" buttonColor="75c8f7" buttonAlpha="0.1"
//         pinActions="yes" titleStatus="info:titleStatus"/>
//
// Text too long for its column ends in "..." (see WidgetPainter).
//
// Up/Down move between fields; Left/Right change a toggle, number or choice,
// or page through a results list; letterUp/letterDown jump through a results
// list by first letter; Select edits text, picks a folder or file, presses a
// button, or opens a link or result; Back leaves.
//
// The title row shows the path of screens to this one ("Manage > Launchers >
// Add a launcher"); clicking an earlier one goes back to it (takeCrumb).
//
// While a one-line text field is edited on a real keyboard, Left/Right, Home,
// End and Delete move and delete in the text too.
//
// The form's first <actions> (Save / Reset and the like; Forms::pinnedActions)
// is drawn as a bar of buttons pinned at the bottom, above the status line and
// the hints, so it's always in view while the rows above it scroll. Down past
// the last row, or Up past the first, goes into it; Left/Right move along it;
// Up leaves it for the last row after entering with Up/Down. Page Down jumps
// to it from anywhere (preferring a button that can run without confirming),
// remembering the row for Page Up to return to;
// without a bar they move a page. pinActions="no" keeps the actions in place.
// The bar always ends with a back button at its right (setBackLabel says
// what it reads; backButton="no" leaves it out): Select on it is Back.
// On a screen opened as a picker (setPicker), the bar has Apply before it.
//
// Statuses, values, notes and results' details the model gives a severity
// (Forms::Severity) are drawn in successColor, warningColor or errorColor.
// A button that can't run now is dimmed; why shows in the hints while it's
// focused. The title row shows the model's titleStatus binding on its right
// (e.g. changes waiting to apply), empty by default.
//
// With a <formHelp> on the same page (FormHelp.h), the focused field's help,
// the form's pictures and a result's picture move to that panel, so the rows
// stay compact (see help()).
//
// A multi-line text field (<text multiline="yes" rows="N">) shows N wrapped
// lines. While it's edited on a real keyboard, Enter starts a new line,
// Ctrl+Enter keeps the text, Escape cancels, and the arrows, Home, End, Page
// Up/Down and Delete move and delete in the text; the on-screen keyboard has
// keys for a new line and the cursor instead.
class FormWidget : public Component
{
public:
    void setLetterControls(bool bound) { letterControls_ = bound; }

    // LetterUp / LetterDown (RetroFE's letterUp and letterDown controls) jump
    // through a results list to the first row starting with the previous or
    // next letter
    enum class Nav { Up, Down, Left, Right, Select, Back, LetterUp, LetterDown, PageUp, PageDown };

    struct Style
    {
        float columnGap = -1.0f;
        float textInset = -1.0f;
        float rowHeight = 0.0f;             // 0: 1.6 x the font size
        float labelWidth = 0.0f;            // 0: 40% of the width
        SDL_Color focusBackground{ 255, 255, 255, 255 };
        float focusBackgroundAlpha = 0.12f;
        std::string focusImage;             // absolute path; drawn behind the focused row
        float noteAlpha = 0.55f;
        float disabledAlpha = 0.35f;
        float rowDetailAlpha = 0.7f;        // a result's detail, and a link's status and marker
        std::string linkMarker = ">";       // at the right of a link
        bool showBackButton = true;         // the back button at the end of the bar
        float crumbAlpha = 0.6f;            // the screens before this one in the title row
        float headerAlpha = 0.7f;           // section headers (headerColor)
        SDL_Color pickerBackground{ 16, 24, 32, 255 };
        float pickerBackgroundAlpha = 0.96f;
        SDL_Color pickerFrame{ 255, 255, 255, 255 };
        SDL_Color separator{ 255, 255, 255, 255 };
        float separatorAlpha = 0.0f;        // a line under headers and between results; 0: none
        SDL_Color imageBackground{ 0, 0, 0, 255 };
        float imageBackgroundAlpha = 0.0f;  // behind pictures and thumbnails; 0: none
        SDL_Color confirmBackground{ 255, 255, 255, 255 };
        float confirmBackgroundAlpha = 0.0f; // over a button waiting for confirmation; 0: none
        SDL_Color progress{ 255, 255, 255, 255 };
        SDL_Color progressBackground{ 255, 255, 255, 255 };
        float progressAlpha = 1.0f, progressBackgroundAlpha = 0.15f, progressHeight = 0.3f;
        SDL_Color button{ 255, 255, 255, 255 };
        float buttonAlpha = 0.06f;          // behind the pinned bar's buttons that aren't focused; 0: none
        std::string onText = "On";
        std::string offText = "Off";
        std::string titleStatus = "info:titleStatus";   // binding shown at the right of the title; "": none
        bool pinActions = true;             // the form's actions as a bar pinned at the bottom
        bool showTitle = true;
        bool showHints = true;
        // titleDetail="info:pendingChanges": a model binding drawn at the
        // right of the title row in infoColor, e.g. "2 changes waiting" while
        // something holds the automatic reload; nothing when empty (the
        // default) or without a title
        std::string titleDetail;
    };

    // Fonts of the same face in other colors; null means the normal font
    enum class FontRole
    {
        Detail,   // rowDetailColor: results' details, links' status and marker
        Header,   // headerColor: section headers
        Status,   // statusColor: the status line after an action that did something
        Info,     // infoColor: the status line when nothing happened (cancelled, undone), and prompts
        Error,    // errorColor: errors, the question of a button to confirm, and Severity::Error
        Warning,  // warningColor: Severity::Warning (else errorColor)
        Success   // successColor: Severity::Ok (else statusColor)
    };

    // What a help panel shows for the focused row (see FormHelp)
    struct Help
    {
        std::string heading;    // the row's label
        std::string detail;     // a link's status, a result's detail, why a button can't run
        Forms::Severity severity = Forms::Severity::None;   // of detail
        std::string text;       // the field's help
        std::string picture;    // absolute path: the row's own picture, else the form's <image>
    };

    // Select on a folder or file field: the manager opens its file browser
    struct Browse
    {
        std::string bind;
        bool folder = false;
        std::string title;
        std::string filterName;
        std::string pattern;
        std::string start;      // the field's start= key
        std::string matching;   // the field's matching= key
        bool picks = false;     // the field's pick="yes": on a picker, the file chosen is what it picks
    };

    FormWidget(Page& p, FontManager* font, FontManager* focusFont, int monitor);
    ~FormWidget() override;

    void setStyle(const Style& style) { style_ = style; }

    void setFont(FontRole role, FontManager* font);

    void bind(const Forms::Form* form, Forms::Model* model);

    // Where the user is, and putting them back there after returning to the form
    Forms::Focus focus() const;
    void restoreFocus(const Forms::Focus& focus);

    // Focuses the field key names (Forms::findField), now or as soon as it's
    // shown, unless the user moves first
    void focusOn(const std::string& key);

    // Whether Select on a folder or file field asks for the file browser
    // (takeBrowse) rather than editing the path as text
    void setCanBrowse(bool canBrowse) { canBrowse_ = canBrowse; }

    // Whether Back closes the manager or returns to the previous screen, for the hints
    void setBackCloses(bool closes) { backCloses_ = closes; }

    // What the back button reads (Forms::backLabel), asked whenever the screen is rebuilt
    void setBackLabel(std::function<std::string()> label) { backLabel_ = std::move(label); stale_ = true; }

    // The titles of the screens under this one, oldest first, for the title row
    void setCrumbs(std::vector<std::string> crumbs) { crumbs_ = std::move(crumbs); stale_ = true; }

    // A crumb was clicked: the screen to go back to (its place in the stack, 0 first), once
    std::optional<size_t> takeCrumb();

    // The screen was opened to pick a value for pickFor (Forms::Picker); call after bind()
    void setPicker(const std::string& pickFor, const std::string& current, const std::string& marked = {});

    // Select now would press the back button (so it's Back, not a move on the screen)
    bool backFocused() const;

    // A help panel draws help() (PageBuilder sets this for a page with a
    // <formHelp>): fields' help and the form's pictures go there, not in the rows
    void setHelpPanel(bool panel) { helpPanel_ = panel; stale_ = true; }
    const Help& help() const { return help_; }
    std::string formId() const { return form_ ? form_->id : ""; }

    // Returns false when Back was pressed outside a text field, i.e. the screen should close
    bool navigate(Nav nav);

    bool click(float x, float y);
    bool clickIsBack(float x, float y) const;
    void wheel(int notches);
    int monitor() const { return baseViewInfo.Monitor; }
    std::pair<float, float> windowToLayout(float x, float y, int width, int height) const;

    // Keyboard typing while a text field is being edited; returns true if used
    bool handleTextEvent(const SDL_Event& e);

    // The text field being edited, for an on-screen keyboard to type into
    bool isEditing() const { return editing_; }
    bool dropdownOpen() const { return pickerField_ != nullptr; }
    const Forms::Field* editingField() const { return editing_ ? focusedField_ : nullptr; }
    Forms::TextEdit& editText() { return edit_; }
    void finishEditing(bool keep);

    // A multi-line field being edited: the cursor up (-1) or down (+1) a line as drawn
    void moveEditLine(int direction);

    // A live field's model gets the text being edited; call after the
    // on-screen keyboard changed it (typed text does this itself)
    void sendLiveText();

    // A value changed outside the widget, e.g. in a file picker
    void markEdited() { edited_ = true; }

    // The screen is rebuilt from the model on input, when the model's
    // generation changes, and a few times a second; this rebuilds it on the
    // next draw, e.g. after setting a value from outside. Pictures check
    // whether their files changed after this, a new screen, an action, or a
    // new generation, and at no other time.
    void invalidate() { stale_ = true; pictures_.recheck(); }

    // Shown under the form until the next action, e.g. a result or a warning
    void setStatus(const std::string& message, Forms::StatusKind kind);
    std::optional<Browse> takeBrowse();

    // An action's result, or a link or result row asking to open a form
    // (Result::open with its parameters)
    std::optional<Forms::Model::Result> takeResult();

    void allocateGraphicsMemory() override;
    void freeGraphicsMemory() override;
    void draw() override;

public:
    bool confirmationArmed() const { return confirm_.armed() != nullptr; }
private:
    bool letterControls_ = false;

    enum class RowKind
    {
        Title, Header, Field, Note, Progress,
        Item,     // a row of a Results field
        Value,    // a Value field, or a further line of its value
        Image,    // an Image field, spanning `span` rows
        Spacer,   // the rest of an image's rows
        TextLine  // a further line of a multi-line text field (`line` of it)
    };
    struct Row
    {
        RowKind kind = RowKind::Note;
        const Forms::Field* field = nullptr;
        std::string text;
        std::string value;      // Field: what it shows, read when the rows were built
        std::string item;       // Item: Forms::rowKey of the result
        std::string detail;     // Item: shown on the right
        std::vector<std::string> columns;
        std::vector<float> columnWidths;
        std::string image;      // Item: thumbnail; Image: the picture
        Forms::Params params;   // Item: what choosing it opens its form with
        std::string action;     // Item: what choosing it runs instead, when set
        int span = 1;          // Image: rows it covers
        int line = 0;           // Field, TextLine of a multi-line text: which of its rows
        bool thumbnail = false; // Item: leave room for thumbnails in this list
        bool link = false;      // Item: drawn with the link marker (Forms::Row::link)
        std::string pick;       // Item: what choosing it picks on a picker (Forms::Row::pick)
        bool focusable = false;
        bool enabled = true;
        bool indent = false;    // notes under a field line up with its value
        bool isError = false;
        std::string problem;    // Field of a button: why it can't run now ("" if it can)
        Forms::Severity severity = Forms::Severity::None;   // Note, Value: the text; Item: the detail; Field: a link's status
    };

    // A button of the pinned action bar
    struct BarButton
    {
        const Forms::Field* field = nullptr;
        bool enabled = true;    // enabledWhen holds (else it's skipped over)
        std::string problem;    // why it can't run now
    };

    // A piece of the hints line, in a font of its own
    struct HintPart
    {
        std::string text;
        FontManager* font = nullptr;   // null: the normal font, at noteAlpha
        bool back = false;
        int priority = 2;              // smaller: dropped first when the line is full
    };

    void buildRows();
    void buildBar();
    void resolveFocus(int previousFocus, int previousBar);
    void addFields(const std::vector<Forms::Field>& fields);
    void addField(const Forms::Field& field);
    void addResults(const Forms::Field& field);
    void addValue(const Forms::Field& field);
    void addImage(const Forms::Field& field);
    void addWrapped(RowKind kind, const std::string& text, bool indent, bool isError = false,
                    Forms::Severity severity = Forms::Severity::None);
    const std::vector<std::string>& wrap(const std::string& text, float width);
    const std::vector<Forms::TextLine>& layout(const std::string& text, float width);
    bool editingMultiline() const;
    float multilineWidth(const Forms::Field& field) const;
    void drawTextLine(const Row& row, float x, float textY, bool highlighted, float alpha);
    void keepFocusVisible(float visibleHeight);
    void moveFocus(int direction);
    void jump(bool back);
    void moveInBar(int direction);
    void focusRow(int row);
    void focusBar(int index);
    int rowOf(const Forms::Field* field, const std::string& item) const;
    std::vector<bool> focusableRows() const;
    bool barCanFocus() const;
    int barTargetIndex() const;
    bool barOnlyBack() const;   // the back button is all the bar has that takes focus
    void pageResults(int direction);
    void jumpLetter(int direction);
    void activate(const Row& row);
    void press(const Forms::Field& button);
    void change(const Forms::Field& field, int direction);
    void startEditing(const Forms::Field& field);
    std::string valueText(const Forms::Field& field);
    std::vector<HintPart> hintParts() const;
    void updateHelp();
    void fillHelp();
    std::vector<std::string> barQuestion(const Forms::Field& field, float width);
    float barHeight();
    void drawBar(float barTop, float left, float width, float padding);
    FontManager* severityFont(Forms::Severity severity, FontManager* plain) const;
    float contentWidth() const;
    float rowHeight() const;
    float labelWidth() const;
    float fontSize() const;
    float pixelScale() const;   // screen pixels per layout unit, for sizing pictures

    void drawPicture(SDL_Texture* texture, float x, float y, float maxWidth, float maxHeight, bool centered, bool backed,
                     float clipTop = -1e9f, float clipBottom = 1e9f);

    std::vector<Forms::HitRect> hits_;
    const Forms::Field* pickerField_ = nullptr;
    std::vector<std::pair<std::string, std::string>> pickerOptions_;
    int pickerSelection_ = 0, pickerTop_ = 0, pickerVisible_ = 1;
    bool mouseDisabledFocus_ = false;
    WidgetPainter painter_;
    Style style_;
    FontManager* detailFont_ = nullptr;
    FontManager* headerFont_ = nullptr;
    FontManager* statusFont_ = nullptr;
    FontManager* infoFont_ = nullptr;
    FontManager* errorFont_ = nullptr;
    FontManager* warningFont_ = nullptr;
    FontManager* successFont_ = nullptr;
    const Forms::Form* form_ = nullptr;
    Forms::Model* model_ = nullptr;

    std::vector<const Forms::Field*> pinned_;   // the form's pinned <actions> (Forms::pinnedActions)
    std::vector<BarButton> bar_;                // their buttons shown now, then Apply and the back button
    Forms::Field backField_;                    // the back button's, and a picker's Apply's (not the form's)
    Forms::Field applyField_;
    std::function<std::string()> backLabel_;
    std::vector<std::string> crumbs_;
    std::optional<size_t> crumb_;
    Forms::Picker picker_;
    std::vector<std::string> shownPicks_;       // the pick values of the rows shown, for Apply
    int barFocus_ = -1;                         // the focused one, or -1 when focus is in the rows
    const Forms::Field* returnField_ = nullptr; // where focus was in the rows before going into the bar
    std::string returnItem_;
    bool edited_ = false;                       // a value was changed on this screen since it opened or an action ran
    bool helpPanel_ = false;
    std::string panelPicture_;                  // the form's first <image>, for the help panel
    std::string panelNotes_;                    // its notes with panel="yes", for rows without help of their own
    Help help_;
    std::string titleStatus_;
    Forms::Severity titleSeverity_ = Forms::Severity::None;

    std::vector<Row> rows_;
    std::vector<std::string> statusLines_;   // status_, wrapped; drawn above the hints
    bool stale_ = true;           // rows_ need building again
    uint32_t builtAt_ = 0;        // SDL ticks
    unsigned generation_ = 0;     // the model's, when built
    std::unordered_map<std::string, std::vector<std::string>> wrapped_;   // by width and text
    std::unordered_map<std::string, std::vector<Forms::TextLine>> layouts_;   // multi-line fields', likewise
    int focus_ = -1;              // index into rows_
    bool focusGuarded_ = false;   // focus landed on a Guarded row (Forms::refocusTarget) because rows
                                  // went away: Select there waits for the user to move first
    std::vector<const Forms::Field*> shownFields_;   // focusable fields of the last build, to tell new ones
    bool initialFocus_ = false;   // apply the form preference on the first row build only
    std::string wantedFocus_;     // focusOn's field not shown yet: focused when it is, until the user moves
    const Forms::Field* focusedField_ = nullptr;  // kept across rebuilds
    std::string focusedItem_;     // and in a results list, the row's key
    bool navigated_ = false;      // user input since this screen opened
    bool restoredFocus_ = false;  // returning to a previously visited screen
    bool manualScroll_ = false;
    float scroll_ = 0.0f;
    int pageRows_ = 10;           // rows that fit, for paging through results
    Forms::Confirm confirm_;

    bool canBrowse_ = false;
    bool backCloses_ = true;
    bool editing_ = false;
    bool justFinishedEditing_ = false;  // the Enter/Esc that ended editing isn't also Select/Back
    bool textInputWasActive_ = false;
    Forms::TextEdit edit_;
    int editTopLine_ = 0;         // a multi-line field being edited: the first line shown
    std::string editOriginal_;    // live fields: what to put back if the edit is cancelled
    std::string liveSent_;        // live fields: what the model was last given

    std::string status_;
    Forms::StatusKind statusKind_ = Forms::StatusKind::Success;
    std::optional<Browse> browse_;
    std::optional<Forms::Model::Result> result_;

    std::unique_ptr<Image> focusImage_;
    TextureCache pictures_;
};
