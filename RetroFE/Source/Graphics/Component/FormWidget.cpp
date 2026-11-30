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
#include "FormWidget.h"
#include "Image.h"
#include "../../SDL.h"
#include "../../Utility/Log.h"
#include "../../Utility/Utils.h"
#include <algorithm>
#include <cmath>

using Forms::Field;
using Forms::FieldType;

namespace
{
    bool isInteractive(FieldType type)
    {
        switch (type) {
        case FieldType::Text:
        case FieldType::Folder:
        case FieldType::File:
        case FieldType::Toggle:
        case FieldType::Number:
        case FieldType::Choice:
        case FieldType::Button:
        case FieldType::Link:
            return true;
        default:
            return false;
        }
    }

    // A field whose Select opens the file browser
    bool isPathField(const Field* field)
    {
        return field && (field->type == FieldType::Folder || field->type == FieldType::File);
    }

    bool isMultiline(const Field* field)
    {
        return field && field->type == FieldType::Text && field->multiline;
    }

    // The screen is rebuilt at least this often, for values that change by
    // themselves, such as the library's progress
    constexpr uint32_t refreshMs = 250;

    // New thumbnails loaded per frame, so paging through a list doesn't stall
    constexpr int thumbnailsPerFrame = 2;

    // Wrapped texts remembered; more and they're all forgotten
    constexpr size_t maxWrapped = 1024;

    // Notes, headers and hints are drawn this much smaller than fields
    constexpr float noteScale = 0.85f;

    // Hit targets other than rows (their index) and the hints' Back (-2)
    constexpr int barHit = 1000000;    // + the bar button's index
    constexpr int optionHit = 2000000; // + the open dropdown's option
    constexpr int crumbHit = 3000000;  // + the crumb's index

    constexpr const char* crumbSeparator = " > ";
}

FormWidget::FormWidget(Page& p, FontManager* font, FontManager* focusFont, int monitor)
    : Component(p)
    , painter_(p, font, focusFont)
{
    baseViewInfo.Monitor = monitor;
    baseViewInfo.Layout = page.getCurrentLayout();
    backField_.type = FieldType::Button;
    applyField_.type = FieldType::Button;
    applyField_.label = "Apply";
    applyField_.primary = true;
}

FormWidget::~FormWidget()
{
    if (editing_) {
        finishEditing(false);
    }
    FormWidget::freeGraphicsMemory();
}

void FormWidget::bind(const Forms::Form* form, Forms::Model* model)
{
    form_ = form;
    model_ = model;
    pickerField_ = nullptr;
    pickerOptions_.clear();
    pinned_ = form && style_.pinActions ? Forms::pinnedActions(*form) : std::vector<const Field*>{};
    bar_.clear();
    picker_.close();
    shownPicks_.clear();
    crumb_.reset();
    barFocus_ = -1;
    returnField_ = nullptr;
    returnItem_.clear();
    edited_ = false;
    help_ = Help{};
    focus_ = -1;
    focusGuarded_ = false;
    shownFields_.clear();
    wantedFocus_.clear();
    initialFocus_ = form && !form->focus.empty();
    focusedField_ = nullptr;
    focusedItem_.clear();
    navigated_ = false;
    restoredFocus_ = false;
    manualScroll_ = false;
    scroll_ = 0.0f;
    status_.clear();
    confirm_.cancel();
    rows_.clear();
    stale_ = true;
    pictures_.recheck();   // a new screen: its pictures may have changed since they were last shown
}

Forms::Focus FormWidget::focus() const
{
    Forms::Focus focus;
    if (form_) {
        focus.field = Forms::fieldIndex(*form_, focusedField_);
        focus.item = focusedItem_;
        focus.scroll = scroll_;
    }
    return focus;
}

void FormWidget::restoreFocus(const Forms::Focus& focus)
{
    if (!form_) {
        return;
    }
    if (focus.field >= 0) initialFocus_ = false;
    focusedField_ = Forms::fieldAt(*form_, focus.field);
    focusedItem_ = focus.item;
    restoredFocus_ = focus.field >= 0;
    scroll_ = focus.scroll;
    focus_ = -1;
    barFocus_ = -1;
    focusGuarded_ = false;
    shownFields_.clear();
    rows_.clear();
    stale_ = true;
}

void FormWidget::focusOn(const std::string& key)
{
    if (!form_ || key.empty()) {
        return;
    }
    initialFocus_ = false;
    wantedFocus_ = key;
    stale_ = true;   // buildRows focuses it if it's shown
}

void FormWidget::setFont(FontRole role, FontManager* font)
{
    switch (role) {
    case FontRole::Detail:  detailFont_ = font; break;
    case FontRole::Header:  headerFont_ = font; break;
    case FontRole::Status:  statusFont_ = font; break;
    case FontRole::Info:    infoFont_ = font; break;
    case FontRole::Error:   errorFont_ = font; break;
    case FontRole::Warning: warningFont_ = font; break;
    case FontRole::Success: successFont_ = font; break;
    }
}

FontManager* FormWidget::severityFont(Forms::Severity severity, FontManager* plain) const
{
    switch (severity) {
    case Forms::Severity::Ok:      return successFont_ ? successFont_ : statusFont_ ? statusFont_ : plain;
    case Forms::Severity::Warning: return warningFont_ ? warningFont_ : errorFont_ ? errorFont_ : plain;
    case Forms::Severity::Error:   return errorFont_ ? errorFont_ : plain;
    case Forms::Severity::None:    break;
    }
    return plain;
}

void FormWidget::allocateGraphicsMemory()
{
    Component::allocateGraphicsMemory();
    painter_.allocateGraphicsMemory(baseViewInfo.Monitor);
    pictures_.setRenderer(SDL::getRenderer(baseViewInfo.Monitor));
    if (!style_.focusImage.empty() && !focusImage_) {
        focusImage_ = std::make_unique<Image>(style_.focusImage, "", page, baseViewInfo.Monitor, false);
        focusImage_->allocateGraphicsMemory();
    }
}

void FormWidget::freeGraphicsMemory()
{
    Component::freeGraphicsMemory();
    painter_.freeGraphicsMemory();
    pictures_.clear();
    if (focusImage_) {
        focusImage_->freeGraphicsMemory();
        focusImage_.reset();
    }
}

void FormWidget::setStatus(const std::string& message, Forms::StatusKind kind)
{
    status_ = message;
    statusKind_ = kind;
    stale_ = true;
}

std::optional<FormWidget::Browse> FormWidget::takeBrowse()
{
    std::optional<Browse> browse = browse_;
    browse_.reset();
    return browse;
}

std::optional<Forms::Model::Result> FormWidget::takeResult()
{
    std::optional<Forms::Model::Result> result = result_;
    result_.reset();
    return result;
}

std::optional<size_t> FormWidget::takeCrumb()
{
    std::optional<size_t> crumb = crumb_;
    crumb_.reset();
    return crumb;
}

void FormWidget::setPicker(const std::string& pickFor, const std::string& current, const std::string& marked)
{
    picker_.open(pickFor, current, marked);
    stale_ = true;
}

bool FormWidget::backFocused() const
{
    return !editing_ && !pickerField_ && barFocus_ >= 0 && barFocus_ < static_cast<int>(bar_.size())
        && bar_[barFocus_].field == &backField_;
}

// --- Layout ------------------------------------------------------------------

float FormWidget::fontSize() const
{
    return baseViewInfo.FontSize > 0 ? baseViewInfo.FontSize : 28.0f;
}

float FormWidget::rowHeight() const
{
    return style_.rowHeight > 0 ? style_.rowHeight : fontSize() * 1.6f;
}

float FormWidget::contentWidth() const
{
    float width = baseViewInfo.Width > 0 ? baseViewInfo.Width
        : static_cast<float>(page.getLayoutWidthByMonitor(baseViewInfo.Monitor)) - baseViewInfo.X;
    return width - fontSize() * 1.2f;   // padding on both sides
}

float FormWidget::labelWidth() const
{
    return style_.labelWidth > 0 ? style_.labelWidth : contentWidth() * 0.4f;
}

float FormWidget::pixelScale() const
{
    int width = 0;
    int height = 0;
    SDL_Renderer* renderer = SDL::getRenderer(baseViewInfo.Monitor);
    int layoutWidth = page.getLayoutWidthByMonitor(baseViewInfo.Monitor);
    int layoutHeight = page.getLayoutHeightByMonitor(baseViewInfo.Monitor);
    if (!renderer || SDL_GetRendererOutputSize(renderer, &width, &height) != 0 || layoutWidth <= 0 || layoutHeight <= 0) {
        return 1.0f;
    }
    return std::max(1.0f, std::max(static_cast<float>(width) / layoutWidth, static_cast<float>(height) / layoutHeight));
}

const std::vector<std::string>& FormWidget::wrap(const std::string& text, float width)
{
    std::string key = std::to_string(std::lround(width)) + '\x1f' + text;
    auto found = wrapped_.find(key);
    if (found != wrapped_.end()) {
        return found->second;
    }
    if (wrapped_.size() >= maxWrapped) {
        wrapped_.clear();
    }
    return wrapped_.emplace(key, painter_.wrap(text, width, fontSize())).first->second;
}

const std::vector<Forms::TextLine>& FormWidget::layout(const std::string& text, float width)
{
    std::string key = std::to_string(std::lround(width)) + '\x1f' + text;
    auto found = layouts_.find(key);
    if (found != layouts_.end()) {
        return found->second;
    }
    if (layouts_.size() >= 64) {
        layouts_.clear();   // one per edit, so they pile up while typing
    }
    float size = fontSize();
    auto measure = [&](const std::string& s) { return painter_.textWidth(s, size); };
    return layouts_.emplace(key, Forms::layoutLines(text, width, measure)).first->second;
}

bool FormWidget::editingMultiline() const
{
    return editing_ && isMultiline(focusedField_);
}

float FormWidget::multilineWidth(const Field& field) const
{
    // Beside the label like other values, or the whole width without one
    return std::max(0.0f, (field.label.empty() ? contentWidth() : contentWidth() - labelWidth()) - (style_.textInset < 0 ? fontSize() * 0.35f : style_.textInset));
}

void FormWidget::addWrapped(RowKind kind, const std::string& text, bool indent, bool isError, Forms::Severity severity)
{
    float width = std::max(0.0f, (indent ? contentWidth() - labelWidth() : contentWidth()) - (style_.textInset < 0 ? fontSize() * 0.35f : style_.textInset));
    if (kind == RowKind::Note) {
        width /= noteScale;   // notes are drawn smaller, so more fits on a line
    }
    // isError marks a question that needs an answer, e.g. a confirmation
    for (const std::string& line : wrap(text, width)) {
        Row row;
        row.kind = kind;
        row.text = line;
        row.indent = indent;
        row.isError = isError;
        row.severity = severity;
        rows_.push_back(row);
    }
}

void FormWidget::addResults(const Field& field)
{
    if (!field.label.empty()) {
        Row header;
        header.kind = RowKind::Header;
        header.text = field.label;
        rows_.push_back(header);
    }
    Forms::Rows results = model_->rows(field.bind, static_cast<size_t>(field.limit));
    if (results.items.empty()) {
        if (!results.empty.empty() || !field.empty.empty()) {
            addWrapped(RowKind::Note, results.empty.empty() ? field.empty : results.empty, false);
        }
        return;
    }
    std::string note = Forms::rowsNote(results);
    if (!note.empty()) {
        addWrapped(RowKind::Note, note, false);
    }
    std::vector<float> widths;
    if (!field.columns.empty()) {
        float size = fontSize();
        float label = 0.0f;
        std::vector<float> values(field.columns.size(), 0.0f);
        for (size_t i = 0; i < values.size(); ++i)
            values[i] = painter_.textWidthWith(headerFont_, field.columns[i], size * noteScale);
        for (const auto& item : results.items) {
            label = std::max(label, painter_.textWidth(item.label, size)
                + (picker_.active() && !item.pick.empty() ? painter_.textWidth("* ", size) : 0.0f));
            for (size_t i = 0; i < values.size() && i < item.columns.size(); ++i)
                values[i] = std::max(values[i], painter_.textWidthWith(detailFont_, item.columns[i], size));
        }
        float inset = style_.textInset < 0 ? size * 0.35f : style_.textInset;
        float columnGap = style_.columnGap < 0 ? size * 1.5f : style_.columnGap;
        widths = Forms::columnWidths(label, values, std::max(0.0f, contentWidth() - inset), columnGap);
        Row header;
        header.kind = RowKind::Header;
        header.columns = field.columns;
        header.columnWidths = widths;
        rows_.push_back(std::move(header));
    }
    bool thumbnails = std::any_of(results.items.begin(), results.items.end(),
                                  [](const Forms::Row& item) { return !item.image.empty(); });
    rows_.reserve(rows_.size() + results.items.size());
    for (Forms::Row& item : results.items) {
        Row row;
        row.kind = RowKind::Item;
        row.field = &field;
        row.item = Forms::rowKey(item);
        row.params = Forms::rowParams(field, item);
        row.text = std::move(item.label);
        row.detail = std::move(item.detail);
        row.columns = std::move(item.columns);
        row.columnWidths = widths;
        row.image = std::move(item.image);
        row.link = item.link;
        row.action = std::move(item.action);
        row.pick = std::move(item.pick);
        if (!row.pick.empty()) {
            shownPicks_.push_back(row.pick);
        }
        row.severity = item.severity;
        row.thumbnail = thumbnails;
        row.focusable = true;
        rows_.push_back(std::move(row));
    }
}

void FormWidget::addValue(const Field& field)
{
    std::string value = model_->get(field.bind);
    if (value.empty()) {
        return;
    }
    // The first line goes next to the label, the rest under it
    Forms::Severity severity = model_->severity(field.bind);
    bool first = true;
    for (const std::string& line : wrap(value, std::max(0.0f, contentWidth() - labelWidth() - (style_.textInset < 0 ? fontSize() * 0.35f : style_.textInset)))) {
        Row row;
        row.kind = RowKind::Value;
        row.field = first ? &field : nullptr;
        row.text = line;
        row.indent = true;
        row.severity = severity;
        rows_.push_back(row);
        first = false;
    }
    if (!field.help.empty()) {
        addWrapped(RowKind::Note, field.help, true);
    }
}

void FormWidget::addImage(const Field& field)
{
    std::string path = model_->get(field.bind);
    if (path.empty()) {
        return;
    }
    // With a help panel, the form's picture is shown there instead
    if (helpPanel_) {
        if (panelPicture_.empty()) {
            panelPicture_ = path;
        }
        return;
    }
    // Loaded at the size it's drawn at; hidden when it can't be loaded (it's tried again later)
    Row row;
    row.kind = RowKind::Image;
    row.field = &field;
    row.image = path;
    row.span = std::max(1, field.rows);
    float scale = pixelScale();
    float width = field.label.empty() ? contentWidth() : contentWidth() - labelWidth();
    TextureCache::State state = TextureCache::State::Missing;
    pictures_.get(path, static_cast<int>(width * scale), static_cast<int>(row.span * rowHeight() * scale), true, &state);
    if (state != TextureCache::State::Ready) {
        return;
    }
    rows_.push_back(row);
    for (int i = 1; i < row.span; i++) {
        Row spacer;
        spacer.kind = RowKind::Spacer;
        rows_.push_back(spacer);
    }
}

void FormWidget::addFields(const std::vector<Field>& fields)
{
    for (const Field& field : fields) {
        addField(field);
    }
}

void FormWidget::addField(const Field& field)
{
    {
        if (!Forms::isVisible(field, *model_)) {
            return;
        }
        switch (field.type) {
        case FieldType::Section: {
            Row header;
            header.kind = RowKind::Header;
            header.text = field.label;
            rows_.push_back(header);
            addFields(field.children);
            break;
        }
        case FieldType::Actions:
            if (std::find(pinned_.begin(), pinned_.end(), &field) != pinned_.end()) {
                // In the bar (buildBar); anything there but buttons stays here
                for (const Field& child : field.children) {
                    if (child.type != FieldType::Button) {
                        addField(child);
                    }
                }
                break;
            }
            addFields(field.children);
            break;

        case FieldType::Note: {
            std::string text = Forms::noteText(field, *model_);
            if (text.empty()) {
                break;
            }
            // panel="yes": the screen's explanation goes to the help panel when there is one
            if (helpPanel_ && field.panel) {
                panelNotes_ += (panelNotes_.empty() ? "" : "\n") + text;
                break;
            }
            addWrapped(RowKind::Note, text, false, false, Forms::noteSeverity(field, *model_));
            break;
        }

        case FieldType::List: {
            std::vector<std::string> values = model_->list(field.bind);
            if (values.empty()) {
                if (!field.empty.empty()) {
                    addWrapped(RowKind::Note, field.empty, false);
                }
                break;
            }
            Row row;
            row.kind = RowKind::Field;
            row.field = &field;
            row.value = std::to_string(values.size()) + ": ";
            for (size_t i = 0; i < values.size() && i < 3; i++) {
                row.value += (i ? ", " : "") + values[i];
            }
            if (values.size() > 3) {
                row.value += ", ...";
            }
            rows_.push_back(row);
            break;
        }

        case FieldType::Results:
            addResults(field);
            break;

        case FieldType::Value:
            addValue(field);
            break;

        case FieldType::Progress: {
            auto value = model_->get(field.bind);
            if (Forms::parseProgress(value).kind != Forms::ProgressKind::Hidden) {
                Row row; row.kind = RowKind::Progress; row.field = &field; row.value = value; rows_.push_back(row);
            }
            break;
        }

        case FieldType::Image:
            addImage(field);
            break;

        default: {
            Row row;
            row.kind = RowKind::Field;
            row.field = &field;
            row.value = valueText(field);
            row.enabled = Forms::isEnabled(field, *model_);
            row.focusable = isInteractive(field.type) && row.enabled;
            if (field.type == FieldType::Link && !field.status.empty()) {
                row.severity = model_->severity(field.status);
            }
            if (field.type == FieldType::Button) {
                row.problem = model_->actionProblem(field.action);
            }
            rows_.push_back(row);
            if (isMultiline(&field)) {
                // Its further lines, each a row of its own so scrolling works as for any row
                for (int line = 1; line < std::max(1, field.rows); line++) {
                    Row more;
                    more.kind = RowKind::TextLine;
                    more.field = &field;
                    more.line = line;
                    more.value = row.value;
                    more.enabled = row.enabled;
                    rows_.push_back(more);
                }
            }

            if (field.type == FieldType::Button) {
                // Why it can't run shows in the hints (and a help panel) while it's focused
                if (confirm_.armed() == &field) {
                    addWrapped(RowKind::Note, Forms::confirmText(field, *model_) + " Select again to confirm.", true, true);
                }
                break;
            }
            // A link shows its status on its own row
            if (!field.status.empty() && field.type != FieldType::Link) {
                std::string status = model_->get(field.status);
                if (!status.empty()) {
                    addWrapped(RowKind::Note, status, true, false, model_->severity(field.status));
                }
            }
            // With a help panel, help and where a setting comes from go there
            if (helpPanel_) {
                break;
            }
            // A link's help goes in the panel or hints: a list of links stays a list
            if (!field.help.empty() && field.type != FieldType::Link) {
                addWrapped(RowKind::Note, field.help, true);
            }
            if (!field.bind.empty()) {
                std::string source = model_->get("info:source:" + field.bind);
                if (!source.empty()) {
                    addWrapped(RowKind::Note, "Set in " + source, true);
                }
            }
            break;
        }
        }
    }
}

void FormWidget::buildBar()
{
    bar_.clear();
    for (const Field* block : pinned_) {
        if (!Forms::isVisible(*block, *model_)) {
            continue;
        }
        for (const Field& child : block->children) {
            if (child.type != FieldType::Button || !Forms::isVisible(child, *model_)) {
                continue;
            }
            BarButton button;
            button.field = &child;
            button.enabled = Forms::isEnabled(child, *model_);
            button.problem = model_->actionProblem(child.action);
            bar_.push_back(button);
        }
    }
    if (picker_.active()) {
        BarButton apply;
        apply.field = &applyField_;
        apply.problem = picker_.applyProblem(shownPicks_);
        bar_.push_back(apply);
    }
    if (style_.showBackButton) {
        backField_.label = backLabel_ ? backLabel_() : backCloses_ ? "Close" : "Back";
        BarButton back;
        back.field = &backField_;
        bar_.push_back(back);
    }
}

void FormWidget::buildRows()
{
    stale_ = false;
    builtAt_ = SDL_GetTicks();
    const int previousFocus = focus_;
    const int previousBar = barFocus_;
    rows_.clear();
    bar_.clear();
    statusLines_.clear();
    panelPicture_.clear();
    panelNotes_.clear();
    shownPicks_.clear();
    if (!form_ || !model_) {
        return;
    }
    generation_ = model_->generation();
    std::string titleText = Forms::title(*form_, *model_);
    titleStatus_ = style_.titleStatus.empty() ? "" : model_->get(style_.titleStatus);
    titleSeverity_ = titleStatus_.empty() ? Forms::Severity::None : model_->severity(style_.titleStatus);
    if (style_.showTitle && (!titleText.empty() || !titleStatus_.empty() || !crumbs_.empty())) {
        Row title;
        title.kind = RowKind::Title;
        title.text = titleText;
        if (!style_.titleDetail.empty()) {
            title.detail = model_->get(style_.titleDetail);   // e.g. changes waiting for a reload
        }
        rows_.push_back(title);
    }
    addFields(form_->fields);
    buildBar();
    if (!status_.empty()) {
        statusLines_ = wrap((statusKind_ == Forms::StatusKind::Error ? "! " : "") + status_, contentWidth());
    }
    resolveFocus(previousFocus, previousBar);
    shownFields_.clear();
    for (const Row& r : rows_) {
        if (r.focusable && r.field && (shownFields_.empty() || shownFields_.back() != r.field)) {
            shownFields_.push_back(r.field);
        }
    }
    for (const BarButton& button : bar_) {
        if (button.enabled) {
            shownFields_.push_back(button.field);
        }
    }
    updateHelp();
}

int FormWidget::rowOf(const Field* field, const std::string& item) const
{
    if (!field) {
        return -1;
    }
    for (size_t i = 0; i < rows_.size(); i++) {
        if (rows_[i].focusable && rows_[i].field == field && rows_[i].item == item) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::vector<bool> FormWidget::focusableRows() const
{
    std::vector<bool> focusable;
    focusable.reserve(rows_.size());
    for (const Row& r : rows_) {
        focusable.push_back(r.focusable);
    }
    return focusable;
}

bool FormWidget::barCanFocus() const
{
    return std::any_of(bar_.begin(), bar_.end(), [](const BarButton& b) { return b.enabled; });
}

bool FormWidget::barOnlyBack() const
{
    return std::none_of(bar_.begin(), bar_.end(), [&](const BarButton& b) { return b.enabled && b.field != &backField_; })
        && std::any_of(bar_.begin(), bar_.end(), [&](const BarButton& b) { return b.field == &backField_; });
}

int FormWidget::barTargetIndex() const
{
    // The first button that can run now, among those that can take focus; not
    // one that asks to confirm (Hide, Delete), when there is one. Not the back
    // button unless it's alone, so the jump lands where it did before it was there.
    if (picker_.active()) {
        for (size_t i = 0; i < bar_.size(); ++i)
            if (bar_[i].field == &applyField_) return static_cast<int>(i);
    }
    const bool skipBack = !barOnlyBack();
    std::vector<int> enabled;
    std::vector<bool> ready;
    for (size_t i = 0; i < bar_.size(); i++) {
        if (bar_[i].enabled && !(skipBack && bar_[i].field == &backField_)) {
            enabled.push_back(static_cast<int>(i));
            ready.push_back(bar_[i].problem.empty() && bar_[i].field->confirm.empty());
        }
    }
    int target = Forms::barTarget(ready);
    return target < 0 ? -1 : enabled[static_cast<size_t>(target)];
}

void FormWidget::focusRow(int row)
{
    if (row < 0 || row >= static_cast<int>(rows_.size())) {
        return;
    }
    manualScroll_ = false;
    focus_ = row;
    barFocus_ = -1;
    focusedField_ = rows_[row].field;
    focusedItem_ = rows_[row].item;
}

void FormWidget::focusBar(int index)
{
    if (index < 0 || index >= static_cast<int>(bar_.size())) {
        return;
    }
    // Remember where it came from in the rows, to go back there
    if (barFocus_ < 0 && focus_ >= 0) {
        returnField_ = rows_[focus_].field;
        returnItem_ = rows_[focus_].item;
    }
    barFocus_ = index;
    focus_ = -1;
    focusedField_ = bar_[index].field;
    focusedItem_.clear();
}

void FormWidget::resolveFocus(int previousFocus, int previousBar)
{
    // The form preference is tried only once; a hidden field must not steal focus later.
    bool initial = initialFocus_;
    if (initial) {
        std::vector<const Field*> fields;
        std::vector<bool> focusable;
        for (const Row& row : rows_) { fields.push_back(row.field); focusable.push_back(row.focusable); }
        bool skipped = false;
        for (size_t i = 0; i < fields.size(); ++i) {
            if (fields[i] && !fields[i]->autoFocus) { focusable[i] = false; skipped = true; }
        }
        int chosen = Forms::initialFocusIndex(fields, focusable, form_->focus, -1);
        if (chosen >= 0 && fields[chosen] && Forms::fieldMatches(*fields[chosen], form_->focus))
            wantedFocus_ = form_->focus;
        else if (skipped && chosen >= 0 && fields[chosen])   // past the autofocus="no" rows
            wantedFocus_ = !fields[chosen]->action.empty() ? fields[chosen]->action
                         : !fields[chosen]->bind.empty() ? fields[chosen]->bind : fields[chosen]->open;
        else
            wantedFocus_.clear();
        for (const auto& button : bar_) {
            if (button.enabled && Forms::fieldMatches(*button.field, form_->focus)) wantedFocus_ = form_->focus;
        }
    }
    initialFocus_ = false;

    // A field focusOn asked for takes focus once it's shown
    if (!wantedFocus_.empty()) {
        for (size_t i = 0; i < bar_.size(); i++) {
            if (bar_[i].enabled && Forms::fieldMatches(*bar_[i].field, wantedFocus_)) {
                focusedField_ = bar_[i].field;
                focusedItem_.clear();
                focusGuarded_ = false;
                wantedFocus_.clear();
                manualScroll_ = false;
                break;
            }
        }
        for (const Row& r : rows_) {
            if (r.focusable && r.field && Forms::fieldMatches(*r.field, wantedFocus_)) {
                focusedField_ = r.field;
                focusedItem_ = r.item;
                previousBar = -1;   // an action requested a row instead of the bar
                focusGuarded_ = false;
                wantedFocus_.clear();
                manualScroll_ = false;
                break;
            }
        }
    }

    if (initial) wantedFocus_.clear();

    // The back button got focus only because no row could take it (a list
    // still loading): the rows have it once one can, unless the user moved
    if (!navigated_ && focusedField_ == &backField_
        && std::any_of(rows_.begin(), rows_.end(), [](const Row& r) { return r.focusable; })) {
        focusedField_ = nullptr;
        focusedItem_.clear();
        previousFocus = -1;
        previousBar = -1;
    }

    if (mouseDisabledFocus_ && focusedField_) {
        if (previousBar >= 0) {
            for (size_t i = 0; i < bar_.size(); ++i) if (bar_[i].field == focusedField_) {
                focus_ = -1; barFocus_ = static_cast<int>(i); return;
            }
        } else {
            for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].kind == RowKind::Field && rows_[i].field == focusedField_) {
                focus_ = static_cast<int>(i); barFocus_ = -1; return;
            }
        }
        mouseDisabledFocus_ = false;
    }
    // The focused button is in the bar
    focus_ = -1;
    barFocus_ = -1;
    for (size_t i = 0; i < bar_.size(); i++) {
        if (bar_[i].enabled && bar_[i].field == focusedField_) {
            barFocus_ = static_cast<int>(i);
            return;
        }
    }
    // A bar button that went away (e.g. Undo changes, once pressed): the first
    // button that can run now, else back to the rows, never an undo or
    // destructive one just because it moved into its place
    if (previousBar >= 0 && focusedField_) {
        int target = barTargetIndex();
        Forms::FocusTarget replacement = Forms::FocusTarget::None;
        if (target >= 0 && bar_[target].problem.empty()) {
            bool wasShown = std::find(shownFields_.begin(), shownFields_.end(), bar_[target].field) != shownFields_.end();
            replacement = Forms::refocusTarget(bar_[target].field, true, wasShown);
        }
        std::vector<Forms::FocusTarget> targets;
        for (const Row& r : rows_) {
            bool wasShown = std::find(shownFields_.begin(), shownFields_.end(), r.field) != shownFields_.end();
            targets.push_back(Forms::refocusTarget(r.field, r.focusable, wasShown));
        }
        Forms::FocusMove move = Forms::refocusBar(targets, rowOf(returnField_, returnItem_), replacement);
        if (move.bar) {
            focusGuarded_ = false;
            barFocus_ = target;
            focusedField_ = bar_[target].field;
            focusedItem_.clear();
            return;
        }
        int back = move.row;
        if (back >= 0) {
            focusRow(back);
            focusGuarded_ = targets[back] == Forms::FocusTarget::Guarded;
            return;
        }
    }

    // Keep the same field, and result, focused while rows come and go around it.
    // When the focused result goes away (e.g. the search changed), stay in its list.
    int sameList = -1;
    for (size_t i = 0; i < rows_.size(); i++) {
        if (!rows_[i].focusable || rows_[i].field != focusedField_) {
            continue;
        }
        if (Forms::keepBrowserResult(form_->id, navigated_, restoredFocus_) && rows_[i].item == focusedItem_) {
            focus_ = static_cast<int>(i);
            break;
        }
        if (sameList < 0) {
            sameList = static_cast<int>(i);
        }
    }
    if (focus_ < 0) {
        focus_ = sameList;
    }
    if (focus_ < 0 && focusedField_ && (previousFocus >= 0 || previousBar >= 0)) {
        // The focused field went away (e.g. a button that hides itself once
        // pressed): stay where it was, or go up. Not onto a file or folder
        // field, a button that asks for confirmation, or a button that has
        // just appeared (the undo of what was pressed) when there's anything
        // else; if it has to be one, Select there waits for a move, so a
        // second press doesn't open a picker or undo the action.
        std::vector<Forms::FocusTarget> targets;
        targets.reserve(rows_.size());
        for (const Row& r : rows_) {
            bool wasShown = std::find(shownFields_.begin(), shownFields_.end(), r.field) != shownFields_.end();
            targets.push_back(Forms::refocusTarget(r.field, r.focusable, wasShown));
        }
        focus_ = Forms::refocusIndex(targets, previousFocus);
        focusGuarded_ = focus_ >= 0 && targets[focus_] == Forms::FocusTarget::Guarded;
    }
    if (focus_ < 0) {
        for (size_t i = 0; i < rows_.size(); i++) {
            if (rows_[i].focusable) {
                focus_ = static_cast<int>(i);
                break;
            }
        }
    }
    if (focus_ >= 0) {
        focusedField_ = rows_[focus_].field;
        focusedItem_ = rows_[focus_].item;
    }
    else if (barCanFocus()) {
        // Nothing in the rows takes focus: prefer a safe bar button.
        int target = barTargetIndex();
        if (previousBar >= 0) {
            std::vector<Forms::FocusTarget> buttons;
            for (const BarButton& button : bar_) {
                bool wasShown = std::find(shownFields_.begin(), shownFields_.end(), button.field) != shownFields_.end();
                buttons.push_back(Forms::refocusTarget(button.field, button.enabled, wasShown));
            }
            target = Forms::refocusBarFallback(buttons, target);
            focusGuarded_ = buttons[target] != Forms::FocusTarget::Free;
        }
        barFocus_ = target;
        focusedField_ = bar_[target].field;
        focusedItem_.clear();
    }

}

void FormWidget::keepFocusVisible(float visibleHeight)
{
    std::vector<Forms::RowShape> shapes;
    shapes.reserve(rows_.size());
    for (const Row& r : rows_) {
        Forms::RowShape shape;
        shape.focusable = r.focusable;
        shape.header = r.kind == RowKind::Header;
        // A multi-line field's further lines, and a confirm question under a button
        shape.attached = (r.kind == RowKind::Note && r.indent) || r.kind == RowKind::TextLine;
        shapes.push_back(shape);
    }
    const float pinned = !rows_.empty() && rows_[0].kind == RowKind::Title ? rowHeight() : 0.0f;
    scroll_ = std::max(0.0f, Forms::scrollToShow(shapes, manualScroll_ ? -1 : focus_, scroll_ + pinned, rowHeight(), visibleHeight - pinned) - pinned);
}

// --- Input ---------------------------------------------------------------------

void FormWidget::moveFocus(int direction)
{
    focusGuarded_ = false;
    if (std::none_of(rows_.begin(), rows_.end(), [](const Row& r) { return r.focusable; })) {
        manualScroll_ = true;
        scroll_ = Forms::scrollRows(scroll_, direction, static_cast<int>(rows_.size()), rowHeight(), pageRows_ * rowHeight());
        return;
    }
    Forms::FocusMove move = Forms::moveFocus(focusableRows(), focus_, barFocus_ >= 0, barCanFocus() ? static_cast<int>(bar_.size()) : 0,
                                             direction, rowOf(returnField_, returnItem_));
    if (move.bar) {
        if (barFocus_ < 0) {
            // In from the rows: its first button that takes focus. Up and Down
            // go on round the screen, so Up from the bar is the last row again
            // (only the jump goes back to where it came from)
            for (size_t i = 0; i < bar_.size(); i++) {
                if (bar_[i].enabled) {
                    focusBar(static_cast<int>(i));
                    returnField_ = nullptr;
                    returnItem_.clear();
                    break;
                }
            }
        }
    }
    else if (move.row >= 0) {
        focusRow(move.row);
    }
}

// The jump control: Page Down to the bar's first button that can run, Page Up back
void FormWidget::jump(bool back)
{
    focusGuarded_ = false;
    if (barFocus_ < 0 && focus_ >= 0 && rows_[focus_].kind == RowKind::Item) {
        const Field* list = rows_[focus_].field;
        int first = focus_, last = focus_;
        while (first > 0 && rows_[first - 1].kind == RowKind::Item && rows_[first - 1].field == list) --first;
        while (last + 1 < static_cast<int>(rows_.size()) && rows_[last + 1].kind == RowKind::Item && rows_[last + 1].field == list) ++last;
        int target = Forms::resultsPageTarget(focus_, first, last, pageRows_, back);
        if (target >= 0) { focusRow(target); return; }
        if (back) {
            for (int i = first - 1; i >= 0; --i) if (rows_[i].focusable) { focusRow(i); return; }
        }
    }
    if (std::none_of(rows_.begin(), rows_.end(), [](const Row& r) { return r.focusable; })) {
        scroll_ = Forms::scrollRows(scroll_, back ? -pageRows_ : pageRows_, static_cast<int>(rows_.size()), rowHeight(), pageRows_ * rowHeight());
        manualScroll_ = true;
        return;
    }
    Forms::FocusMove move = Forms::jumpFocus(focusableRows(), focus_, barFocus_ >= 0, barCanFocus() ? static_cast<int>(bar_.size()) : 0,
                                             back, pageRows_, rowOf(returnField_, returnItem_));
    if (move.bar) {
        if (barFocus_ < 0) {
            focusBar(barTargetIndex());
        }
    }
    else if (move.row >= 0) {
        focusRow(move.row);
    }
}

// Left/Right along the bar, to the next button that takes focus
void FormWidget::moveInBar(int direction)
{
    for (int i = barFocus_ + direction; i >= 0 && i < static_cast<int>(bar_.size()); i += direction) {
        if (bar_[i].enabled) {
            focusBar(i);
            return;
        }
    }
}

// Left/Right in a results list: a page at a time, staying in the list
void FormWidget::pageResults(int direction)
{
    if (focus_ < 0) {
        return;
    }
    const Field* list = rows_[focus_].field;
    int target = focus_;
    for (int step = 0; step < pageRows_; step++) {
        int next = target + direction;
        if (next < 0 || next >= static_cast<int>(rows_.size()) || rows_[next].kind != RowKind::Item || rows_[next].field != list) {
            break;
        }
        target = next;
    }
    manualScroll_ = false;
    focus_ = target;
    focusedItem_ = rows_[target].item;
}

// letterUp/letterDown in a results list: to the first row of the previous or next letter
void FormWidget::jumpLetter(int direction)
{
    if (focus_ < 0 || rows_[focus_].kind != RowKind::Item) {
        return;
    }
    const Field* list = rows_[focus_].field;
    int first = focus_;
    while (first > 0 && rows_[first - 1].kind == RowKind::Item && rows_[first - 1].field == list) {
        first--;
    }
    std::vector<std::string> labels;
    for (int i = first; i < static_cast<int>(rows_.size()) && rows_[i].kind == RowKind::Item && rows_[i].field == list; i++) {
        labels.push_back(rows_[i].text);
    }
    int target = first + Forms::letterJump(labels, focus_ - first, direction);
    manualScroll_ = false;
    focus_ = target;
    focusedItem_ = rows_[target].item;
}

std::pair<float, float> FormWidget::windowToLayout(float x, float y, int width, int height) const
{
    return Forms::windowToLayout(x, y, width, height, page.getLayoutWidthByMonitor(baseViewInfo.Monitor),
                                 page.getLayoutHeightByMonitor(baseViewInfo.Monitor), SDL::getRotation(baseViewInfo.Monitor),
                                 SDL::isMirrored(baseViewInfo.Monitor),
                                 SDL::isFullscreen(baseViewInfo.Monitor) ? (SDL::getDisplayWidth(baseViewInfo.Monitor) - width) / 2 : 0,
                                 SDL::isFullscreen(baseViewInfo.Monitor) ? (SDL::getDisplayHeight(baseViewInfo.Monitor) - height) / 2 : 0);
}

bool FormWidget::clickIsBack(float x, float y) const
{
    if (editing_ || pickerField_) {
        return false;
    }
    // The hints' Back, the back button, or a crumb (going back that far)
    int hit = Forms::hitTest(hits_, x, y);
    return hit == -2 || hit >= crumbHit
        || (hit >= barHit && hit < optionHit && hit - barHit < static_cast<int>(bar_.size())
            && bar_[hit - barHit].field == &backField_);
}

bool FormWidget::click(float x, float y)
{
    if (editing_) {
        int hit = Forms::hitTest(hits_, x, y);
        if (hit == focus_) return true;
        finishEditing(true);
        justFinishedEditing_ = false;
    }
    if (pickerField_) {
        int hit = Forms::hitTest(hits_, x, y);
        if (hit >= optionHit && hit - optionHit < static_cast<int>(pickerOptions_.size())) {
            pickerSelection_ = hit - optionHit;
            return navigate(Nav::Select);
        }
        pickerField_ = nullptr;
        stale_ = true;
        return true;
    }
    int hit = Forms::hitTest(hits_, x, y);
    if (hit == -1) {
        if (confirm_.armed()) { confirm_.cancel(); stale_ = true; }
        return true;
    }
    if (hit == -2) return navigate(Nav::Back);
    if (hit >= crumbHit) {
        if (hit - crumbHit < static_cast<int>(crumbs_.size())) crumb_ = static_cast<size_t>(hit - crumbHit);
        return true;
    }
    mouseDisabledFocus_ = false;
    if (hit >= barHit) {
        int index = hit - barHit;
        if (index >= static_cast<int>(bar_.size())) return true;
        if (bar_[index].field == &backField_) return navigate(Nav::Back);   // as the hints' Back
        if (barFocus_ != index) confirm_.cancel();
        focusBar(index);
        focusGuarded_ = false;
        if (!bar_[index].enabled || !bar_[index].problem.empty()) { mouseDisabledFocus_ = true; navigated_ = true; wantedFocus_.clear(); stale_ = true; return true; }
    } else {
        if (hit >= static_cast<int>(rows_.size())) return true;
        if (focus_ != hit) confirm_.cancel();
        focusRow(hit);
        focusGuarded_ = false;
        if (!rows_[hit].enabled || !rows_[hit].problem.empty()) { mouseDisabledFocus_ = true; navigated_ = true; wantedFocus_.clear(); stale_ = true; return true; }
    }
    return navigate(Nav::Select);
}

void FormWidget::wheel(int notches)
{
    if (!notches || editing_) return;
    if (pickerField_) {
        pickerSelection_ = std::clamp(pickerSelection_ - notches * 3, 0, std::max(0, static_cast<int>(pickerOptions_.size()) - 1));
        stale_ = true;
        return;
    }
    if (stale_ || rows_.empty()) buildRows();
    scroll_ = Forms::scrollRows(scroll_, -notches * 3, static_cast<int>(rows_.size()), rowHeight(), (pageRows_ + 1) * rowHeight());
    manualScroll_ = true;
    const float pinned = !rows_.empty() && rows_[0].kind == RowKind::Title ? rowHeight() : 0.0f;
    if (focus_ >= 0 && (focus_ * rowHeight() < scroll_ + pinned || (focus_ + 1) * rowHeight() > scroll_ + (pageRows_ + 1) * rowHeight())) {
        int best = -1;
        for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
            if (rows_[i].focusable && i * rowHeight() >= scroll_ + pinned && (i + 1) * rowHeight() <= scroll_ + (pageRows_ + 1) * rowHeight() &&
                (best < 0 || std::abs(i - focus_) < std::abs(best - focus_))) best = i;
        }
        if (best >= 0) { focusRow(best); manualScroll_ = true; }
    }
    stale_ = true;
}

bool FormWidget::navigate(Nav nav)
{
    if (!form_ || !model_) {
        return nav != Nav::Back;
    }
    if (pickerField_) {
        int count = static_cast<int>(pickerOptions_.size());
        if (nav == Nav::Back) pickerField_ = nullptr;
        else if (nav == Nav::Select) {
            if (count) {
                std::string before = model_->get(pickerField_->bind);
                model_->set(pickerField_->bind, pickerOptions_[pickerSelection_].first);
                if (model_->get(pickerField_->bind) != before) markEdited();
            }
            pickerField_ = nullptr;
        } else if (count) {
            if (nav == Nav::LetterUp || nav == Nav::LetterDown) {
                std::vector<std::string> labels;
                for (const auto& option : pickerOptions_) labels.push_back(option.second);
                pickerSelection_ = Forms::letterJump(labels, pickerSelection_, nav == Nav::LetterDown ? 1 : -1);
            } else {
                int delta = nav == Nav::Up ? -1 : nav == Nav::Down ? 1 :
                    (nav == Nav::Left || nav == Nav::PageUp) ? -pickerVisible_ :
                    (nav == Nav::Right || nav == Nav::PageDown) ? pickerVisible_ : 0;
                pickerSelection_ = std::clamp(pickerSelection_ + delta, 0, count - 1);
            }
        }
        stale_ = true;
        return true;
    }
    // While editing, the controls drive the on-screen keyboard instead
    if (editing_) {
        return true;
    }
    if (justFinishedEditing_ && (nav == Nav::Select || nav == Nav::Back)) {
        justFinishedEditing_ = false;
        return true;
    }
    if (stale_ || rows_.empty()) {
        buildRows();
    }
    navigated_ = true;
    stale_ = true;   // whatever happens next shows on the next draw
    wantedFocus_.clear();   // the user is moving on: an action's focus request is dropped

    // Select on the back button is Back, whatever Back does here
    if (nav == Nav::Select && backFocused()) {
        nav = Nav::Back;
    }
    const Row* row = focus_ >= 0 ? &rows_[focus_] : nullptr;
    const bool inBar = barFocus_ >= 0;
    const Field* field = row ? row->field : inBar ? bar_[barFocus_].field : nullptr;
    static const char* const names[] = { "Up", "Down", "Left", "Right", "Select", "Back", "LetterUp", "LetterDown", "PageUp", "PageDown" };
    LOG_DEBUG("Forms", std::string(names[static_cast<int>(nav)]) + " on " + (field ? field->label : "nothing") + (inBar ? " (bar)" : ""));

    // Anything but confirming disarms a button waiting for confirmation; Back only does that
    if (confirm_.armed() && !(nav == Nav::Select && field == confirm_.armed())) {
        confirm_.cancel();
        if (nav == Nav::Back) {
            return true;
        }
    }

    // Only a Select straight after rows went away is held back on a file or folder field
    if (nav != Nav::Select) {
        focusGuarded_ = false;
    }

    if ((nav == Nav::Select || nav == Nav::Left || nav == Nav::Right) &&
        ((row && !Forms::canActivate(row->enabled, row->problem)) ||
         (inBar && !Forms::canActivate(bar_[barFocus_].enabled, bar_[barFocus_].problem)))) return true;
    mouseDisabledFocus_ = false;

    switch (nav) {
    case Nav::Up:
        moveFocus(-1);
        break;
    case Nav::Down:
        moveFocus(1);
        break;
    case Nav::Left:
    case Nav::Right: {
        // A screen of notes pages them, as it did before the back button made a bar of it
        const bool pagesNotes = !row && (!inBar
            || (barOnlyBack() && std::none_of(rows_.begin(), rows_.end(), [](const Row& r) { return r.focusable; })));
        if (inBar && !pagesNotes) {
            moveInBar(nav == Nav::Right ? 1 : -1);
        }
        else if (row && row->kind == RowKind::Item) {
            if (field && field->letterJump) {
                jumpLetter(nav == Nav::Right ? 1 : -1);
            }
            else {
                pageResults(nav == Nav::Right ? 1 : -1);
            }
        }
        else if (pagesNotes) {
            manualScroll_ = true;
            scroll_ = Forms::scrollRows(scroll_, (nav == Nav::Right ? 1 : -1) * pageRows_,
                                        static_cast<int>(rows_.size()), rowHeight(), pageRows_ * rowHeight());
        }
        else if (field) {
            if ((field->type == FieldType::Folder || field->type == FieldType::File) && nav == Nav::Right) {
                startEditing(*field);
            }
            else {
                change(*field, nav == Nav::Right ? 1 : -1);
            }
        }
        break;
    }
    case Nav::PageUp:
    case Nav::PageDown:
        jump(nav == Nav::PageUp);
        break;
    case Nav::Select:
        if (inBar) {
            if (!focusGuarded_) {
                press(*field);
            }
        }
        else if (row && field) {
            activate(*row);
        }
        break;
    case Nav::LetterUp:
    case Nav::LetterDown:
        jumpLetter(nav == Nav::LetterDown ? 1 : -1);
        break;
    case Nav::Back:
        return false;
    }
    return true;
}

void FormWidget::press(const Field& button)
{
    if (&button == &applyField_) {
        if (picker_.applyProblem(shownPicks_).empty()) {
            result_ = picker_.apply();
        }
        return;
    }
    if (model_->actionProblem(button.action).empty() && confirm_.select(button)) {
        result_ = model_->runAction(button.action);
        edited_ = false;       // what was changed has been dealt with (saved, reset...)
        pictures_.recheck();   // it may have written artwork
    }
}

void FormWidget::activate(const Row& row)
{
    const Field& field = *row.field;
    switch (field.type) {
    case FieldType::Text:
    case FieldType::Number:
        startEditing(field);
        break;
    case FieldType::Folder:
    case FieldType::File:
        if (canBrowse_ && focusGuarded_) {
            break;   // focus only got here because rows went away; the user moves first
        }
        if (canBrowse_) {
            Browse browse;
            browse.bind = field.bind;
            browse.folder = field.type == FieldType::Folder;
            browse.title = field.label;
            browse.filterName = field.filterName;
            browse.pattern = field.pattern;
            browse.start = field.start;
            browse.matching = field.matching;
            browse.picks = field.picks;
            browse_ = browse;
        }
        else {
            startEditing(field);
        }
        break;
    case FieldType::Choice:
        if (field.picker) {
            pickerOptions_ = model_->options(field.options);
            if (!pickerOptions_.empty()) {
                pickerField_ = &field;
                pickerSelection_ = 0;
                for (size_t i = 0; i < pickerOptions_.size(); ++i)
                    if (pickerOptions_[i].first == model_->get(field.bind)) pickerSelection_ = static_cast<int>(i);
                pickerTop_ = 0;
            }
            break;
        }
        change(field, 1);
        break;
    case FieldType::Toggle:
        change(field, 1);
        break;
    case FieldType::Button:
        if (focusGuarded_) {
            break;   // move before activating a newly focused action
        }
        press(field);
        break;
    case FieldType::Link:
    case FieldType::Results:
        if (picker_.mark(row.pick)) {
            edited_ = true;   // the hints point at Apply
        }
        else if (!row.action.empty()) {
            // A row that does something rather than open a screen (e.g. the file browser's files)
            if (model_->actionProblem(row.action).empty()) {
                result_ = model_->runAction(row.action);
            }
        }
        else if (!field.open.empty()) {
            Forms::Model::Result open;
            open.ok = true;
            open.open = field.open;
            if (field.type == FieldType::Results) {
                open.params = row.params;
            }
            else {
                open.keepParams = true;
                if (!field.pickFor.empty()) open.params = { { "pickFor", field.pickFor } };
            }
            result_ = open;
        }
        break;
    default:
        break;
    }
}

void FormWidget::change(const Field& field, int direction)
{
    const std::string before = model_->get(field.bind);
    switch (field.type) {
    case FieldType::Toggle:
        model_->set(field.bind, Forms::isTruthy(model_->get(field.bind)) ? "no" : "yes");
        break;
    case FieldType::Number: {
        int value = Utils::convertInt(model_->get(field.bind)) + direction;
        if (field.max > field.min) {
            value = std::clamp(value, field.min, field.max);
        }
        model_->set(field.bind, std::to_string(value));
        break;
    }
    case FieldType::Choice: {
        auto options = model_->options(field.options);
        if (options.empty()) {
            break;
        }
        std::string value = model_->get(field.bind);
        int count = static_cast<int>(options.size());
        int index = 0;
        for (int i = 0; i < count; i++) {
            if (options[i].first == value) {
                index = i;
            }
        }
        index = ((index + direction) % count + count) % count;
        model_->set(field.bind, options[index].first);
        break;
    }
    default:
        break;
    }
    if (model_->get(field.bind) != before) {
        markEdited();
    }
}

void FormWidget::startEditing(const Field& field)
{
    editing_ = true;
    focusGuarded_ = false;
    edit_.set(model_->get(field.bind));   // the cursor at the end
    editTopLine_ = 0;
    editOriginal_ = edit_.text;
    liveSent_ = edit_.text;
    stale_ = true;
    LOG_DEBUG("Forms", "Editing " + field.label);
    textInputWasActive_ = SDL_IsTextInputActive() == SDL_TRUE;
    SDL_StartTextInput();
}

void FormWidget::sendLiveText()
{
    if (editing_ && focusedField_ && focusedField_->live && model_ && edit_.text != liveSent_) {
        liveSent_ = edit_.text;
        model_->set(focusedField_->bind, edit_.text);
        stale_ = true;
    }
}

void FormWidget::moveEditLine(int direction)
{
    if (!editingMultiline()) {
        return;
    }
    float size = fontSize();
    auto measure = [&](const std::string& s) { return painter_.textWidth(s, size); };
    const std::vector<Forms::TextLine>& lines = layout(edit_.text, multilineWidth(*focusedField_));
    edit_.cursor = Forms::moveCursorVertically(edit_.text, lines, edit_.cursor, direction, measure);
}

void FormWidget::finishEditing(bool keep)
{
    if (!editing_) {
        return;
    }
    editing_ = false;
    justFinishedEditing_ = true;
    stale_ = true;
    if (!textInputWasActive_) {
        SDL_StopTextInput();
    }
    if (!focusedField_ || !model_) {
        return;
    }
    if (keep) {
        if (focusedField_->type == FieldType::Number) {
            int value = Utils::convertInt(edit_.text);
            if (focusedField_->max > focusedField_->min) {
                value = std::clamp(value, focusedField_->min, focusedField_->max);
            }
            edit_.set(std::to_string(value));
        }
        if (picker_.active() && focusedField_->picks && !edit_.text.empty()) {
            result_ = picker_.apply();
            result_->pick = edit_.text;
        } else model_->set(focusedField_->bind, edit_.text);
        LOG_DEBUG("Forms", focusedField_->label + " set to \"" + edit_.text + "\"");
        if (edit_.text != editOriginal_ && !focusedField_->live) {
            edited_ = true;   // the hints point at Save (when there's a bar and it can run now)
        }
    }
    else if (focusedField_->live && liveSent_ != editOriginal_) {
        model_->set(focusedField_->bind, editOriginal_);
    }
}

bool FormWidget::handleTextEvent(const SDL_Event& e)
{
    if (!editing_) {
        return false;
    }
    bool number = focusedField_ && focusedField_->type == FieldType::Number;
    bool multiline = editingMultiline();

    if (e.type == SDL_TEXTINPUT) {
        std::string text = e.text.text;
        if (number) {
            text.erase(std::remove_if(text.begin(), text.end(), [](char c) { return !(c == '-' || (c >= '0' && c <= '9')); }), text.end());
        }
        edit_.insert(text);
        sendLiveText();
        return true;
    }
    if (e.type == SDL_KEYDOWN) {
        SDL_Keycode key = e.key.keysym.sym;
        bool ctrl = (e.key.keysym.mod & KMOD_CTRL) != 0;
        if (key == SDLK_BACKSPACE) {
            edit_.backspace();
            sendLiveText();
        }
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            // In a multi-line field Enter starts a new line and Ctrl+Enter keeps the text
            if (multiline && !ctrl) {
                edit_.insert("\n");
                sendLiveText();
            }
            else {
                finishEditing(true);
            }
        }
        else if (key == SDLK_ESCAPE) {
            finishEditing(false);
        }
        else if (key == SDLK_v && ctrl && SDL_HasClipboardText()) {
            char* clipboard = SDL_GetClipboardText();
            std::string text = clipboard ? clipboard : "";
            SDL_free(clipboard);
            // Line breaks only where the field has lines, and always as "\n"
            text.erase(std::remove_if(text.begin(), text.end(), [&](char c) { return c == '\r' || (c == '\n' && !multiline); }),
                       text.end());
            edit_.insert(text);
            sendLiveText();
        }
        else if (!multiline && (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_HOME || key == SDLK_END || key == SDLK_DELETE)) {
            // A one-line field: the cursor moves in the text too (the manager
            // leaves the arrows to the on-screen keyboard while that's shown)
            switch (key) {
            case SDLK_LEFT: edit_.left(); break;
            case SDLK_RIGHT: edit_.right(); break;
            case SDLK_HOME: edit_.home(); break;
            case SDLK_END: edit_.end(); break;
            default: edit_.erase(); sendLiveText(); break;
            }
        }
        else if (multiline && (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_UP || key == SDLK_DOWN
                               || key == SDLK_HOME || key == SDLK_END || key == SDLK_DELETE
                               || key == SDLK_PAGEUP || key == SDLK_PAGEDOWN)) {
            // The cursor keys move in the text (the manager leaves them to the
            // on-screen keyboard while that's shown)
            float size = fontSize();
            auto measure = [&](const std::string& s) { return painter_.textWidth(s, size); };
            const std::vector<Forms::TextLine>& lines = layout(edit_.text, multilineWidth(*focusedField_));
            int page = std::max(1, focusedField_->rows - 1);
            switch (key) {
            case SDLK_LEFT: edit_.left(); break;
            case SDLK_RIGHT: edit_.right(); break;
            case SDLK_UP:
            case SDLK_DOWN:
                edit_.cursor = Forms::moveCursorVertically(edit_.text, lines, edit_.cursor, key == SDLK_UP ? -1 : 1, measure);
                break;
            case SDLK_PAGEUP:
            case SDLK_PAGEDOWN:
                for (int i = 0; i < page; i++) {
                    edit_.cursor = Forms::moveCursorVertically(edit_.text, lines, edit_.cursor, key == SDLK_PAGEUP ? -1 : 1, measure);
                }
                break;
            case SDLK_HOME: edit_.cursor = ctrl ? 0 : Forms::lineHome(lines, edit_.cursor); break;
            case SDLK_END: edit_.cursor = ctrl ? edit_.text.size() : Forms::lineEnd(edit_.text, lines, edit_.cursor); break;
            case SDLK_DELETE: edit_.erase(); sendLiveText(); break;
            default: break;
            }
        }
        else {
            // Arrows and the like belong to the on-screen keyboard
            return false;
        }
        return true;
    }
    return e.type == SDL_TEXTEDITING;
}

// --- Drawing -----------------------------------------------------------------

// What a field shows, read when the rows are built
std::string FormWidget::valueText(const Field& field)
{
    switch (field.type) {
    case FieldType::Toggle:
        return Forms::isTruthy(model_->get(field.bind)) ? style_.onText : style_.offText;
    case FieldType::Choice: {
        std::string value = model_->get(field.bind);
        for (const auto& [optionValue, optionLabel] : model_->options(field.options)) {
            if (optionValue == value) {
                return optionLabel;
            }
        }
        return value;
    }
    case FieldType::Link:
        return field.status.empty() ? "" : model_->get(field.status);
    case FieldType::Button:
        return "";
    default:
        return model_->get(field.bind);
    }
}

std::vector<FormWidget::HintPart> FormWidget::hintParts() const
{
    std::vector<HintPart> parts;
    auto add = [&](const std::string& text, FontManager* font = nullptr, int priority = 2) {
        if (!text.empty()) {
            parts.push_back(HintPart{ text, font, false, priority });
        }
    };
    if (pickerField_) { add("Select: choose   Back: cancel"); return parts; }
    if (editing_) {
        add(editingMultiline() ? "Enter: new line   Ctrl+Enter: keep   Esc: cancel   Ctrl+V: paste"
                               : "Type, then Enter to keep or Esc to cancel. Ctrl+V pastes.");
        return parts;
    }
    const bool inBar = barFocus_ >= 0 && barFocus_ < static_cast<int>(bar_.size());
    const Row* row = focus_ >= 0 && focus_ < static_cast<int>(rows_.size()) ? &rows_[focus_] : nullptr;
    const Field* field = row ? row->field : inBar ? bar_[barFocus_].field : nullptr;
    if (field && confirm_.armed() == field) {
        add("Select: " + field->label + "   Anything else: cancel");
        return parts;
    }
    if (row && row->kind == RowKind::Item) {
        add(picker_.active() && !row->pick.empty() ? "Select: choose"
            : row->action.empty() && (!field || field->open.empty()) ? "" : row->action.compare(0, 12, "browse.pick:") == 0 ? "Select: choose" : "Select: open");
        add("Page up/down: page");
        add(field && field->letterJump ? "Left/Right: letter" : "Left/Right: page", nullptr, field && field->letterJump ? 0 : 1);
        if (letterControls_) {
            add("Letter up/down: letter", nullptr, 0);
        }
    }
    else if (field) {
        const std::string& problem = inBar ? bar_[barFocus_].problem : row->problem;
        switch (field->type) {
        case FieldType::Text:   add("Select: edit"); break;
        case FieldType::Number: add("Left/Right: change   Select: type"); break;
        case FieldType::Toggle: add("Select: change"); break;
        case FieldType::Choice: add(field->picker ? "Select: choose   Left/Right: change" : "Left/Right: change"); break;
        case FieldType::Button:
            // A button that can't run says why while it's focused, rather than on a row of its own
            if (problem.empty()) {
                add(focusGuarded_ ? "Move, then Select: " + field->label : "Select: " + field->label);
            }
            else if (!helpPanel_) {
                add(problem, infoFont_ ? infoFont_ : detailFont_, -2);   // a help panel says why instead
            }
            break;
        case FieldType::Link:   add("Select: open"); break;
        case FieldType::Folder:
        case FieldType::File:
            add(!canBrowse_ ? "Select: edit"
                : focusGuarded_ ? "Any direction, then Select: browse   Right: type"
                : "Select: browse   Right: type");
            break;
        default: break;
        }
    }
    if (std::none_of(rows_.begin(), rows_.end(), [](const Row& r) { return r.focusable; })) {
        add(inBar && !barOnlyBack() ? "Up/Down: scroll   Page up/down: page" : "Up/Down: scroll   Left/Right: page   Page up/down: page");
    }
    // The jump to the pinned bar; after a change that can be saved, in the success color
    if (barCanFocus() && !(row && row->kind == RowKind::Item)) {
        if (inBar) {
            if (!barOnlyBack()) {
                add("Left/Right: choose");
            }
            if (std::any_of(rows_.begin(), rows_.end(), [](const Row& r) { return r.focusable; })) {
                add("Page up: back");
            }
        }
        else {
            // Not when it's to the back button: "Back: return" says that already
            int target = barTargetIndex();
            const BarButton& button = bar_[target];
            bool ready = button.field == &applyField_ ? button.enabled && button.problem.empty()
                : Forms::primaryHint(*button.field, edited_, button.enabled && button.problem.empty());
            if (button.field != &backField_) {
                add("Page down: " + button.field->label, ready ? severityFont(Forms::Severity::Ok, nullptr) : nullptr, button.field->primary ? 4 : 3);
            }
        }
    }
    // Informational text is drawn last, in the room navigation leaves.
    HintPart information;
    bool hasInformation = false;
    auto informational = std::find_if(parts.begin(), parts.end(), [](const HintPart& part) { return part.priority < 0; });
    if (informational != parts.end()) {
        information = *informational;
        parts.erase(informational);
        hasInformation = true;
    }
    add(backCloses_ ? "Back: close" : "Back: return", nullptr, 3);
    parts.back().back = true;
    if (!helpPanel_ && field && field->type == FieldType::Link) {
        add(field->help, nullptr, -1);
    }
    if (hasInformation) parts.push_back(information);
    return parts;
}

void FormWidget::updateHelp()
{
    fillHelp();
    // A row with nothing to say about itself: the screen's explanation (notes with panel="yes")
    if (help_.text.empty()) {
        help_.text = panelNotes_;
    }
}

void FormWidget::fillHelp()
{
    help_ = Help{};
    auto pictureOf = [&](const Field* field) {
        std::string picture = field && !field->preview.empty() ? model_->get(field->preview) : "";
        return picture.empty() ? panelPicture_ : picture;
    };
    if (barFocus_ >= 0 && barFocus_ < static_cast<int>(bar_.size())) {
        const BarButton& button = bar_[barFocus_];
        help_.heading = button.field->label;
        help_.detail = button.problem;
        help_.severity = button.problem.empty() ? Forms::Severity::None : Forms::Severity::Warning;
        help_.text = button.field->help;
        help_.picture = pictureOf(button.field);
        return;
    }
    if (focus_ < 0 || focus_ >= static_cast<int>(rows_.size())) {
        help_.picture = panelPicture_;
        return;
    }
    const Row& row = rows_[focus_];
    const Field* field = row.field;
    if (row.kind == RowKind::Item) {
        help_.heading = row.text;
        help_.detail = row.detail;
        help_.severity = row.severity;
        help_.text = field ? field->help : "";
        help_.picture = row.image.empty() ? pictureOf(field) : row.image;
        return;
    }
    if (!field) {
        return;
    }
    help_.heading = field->label;
    if (field->type == FieldType::Link) {
        help_.detail = row.value;
        help_.severity = row.severity;
    }
    else if (field->type == FieldType::Button) {
        help_.detail = row.problem;
        help_.severity = row.problem.empty() ? Forms::Severity::None : Forms::Severity::Warning;
    }
    help_.text = field->help;
    if (!field->bind.empty()) {
        std::string source = model_->get("info:source:" + field->bind);
        if (!source.empty()) {
            help_.text += (help_.text.empty() ? "" : "\n") + std::string("Set in ") + source;
        }
    }
    help_.picture = pictureOf(field);
}

// One row of a multi-line text field: line row.line of what's shown (while
// it's edited, counted from the first line in view), with the cursor
void FormWidget::drawTextLine(const Row& row, float x, float textY, bool highlighted, float alpha)
{
    const Field& field = *row.field;
    const float size = fontSize();
    const float width = multilineWidth(field);
    bool editingThis = editing_ && focusedField_ == &field;
    const std::string& text = editingThis ? edit_.text : row.value;
    if (text.empty() && !editingThis) {
        if (row.line == 0 && !field.hint.empty()) {
            painter_.text(field.hint, x, textY, width, size, false, style_.noteAlpha * alpha);
        }
        return;
    }
    const std::vector<Forms::TextLine>& lines = layout(text, width);
    size_t index = static_cast<size_t>((editingThis ? editTopLine_ : 0) + row.line);
    if (index >= lines.size()) {
        return;
    }
    const Forms::TextLine& line = lines[index];
    std::string shown = text.substr(line.start, line.end - line.start);
    while (!shown.empty() && (shown.back() == ' ' || shown.back() == '\r')) {
        shown.pop_back();   // spaces where a line wraps hang past the edge
    }
    int span = std::max(1, field.rows);
    if (!editingThis && row.line == span - 1 && lines.size() > static_cast<size_t>(span)) {
        shown += " ...";   // more than fits: shown in full while it's edited
    }
    painter_.text(shown, x, textY, width, size, highlighted, alpha);
    if (editingThis && Forms::lineAt(lines, edit_.cursor) == index) {
        size_t cursor = std::clamp(edit_.cursor, line.start, line.end);
        float caretX = x + painter_.textWidth(text.substr(line.start, cursor - line.start), size);
        float bar = painter_.textWidth("|", size);
        painter_.text("|", caretX - bar / 2.0f, textY, bar * 2.0f, size, true, alpha);
    }
}

// Fits the picture in the box, keeping its shape, at the box's top left or
// centred in it; backed: on imageBackgroundColor, a little larger than the picture
void FormWidget::drawPicture(SDL_Texture* picture, float x, float y, float maxWidth, float maxHeight, bool centered, bool backed,
                             float clipTop, float clipBottom)
{
    int w = 0;
    int h = 0;
    if (!picture || SDL_QueryTexture(picture, nullptr, nullptr, &w, &h) != 0 || w <= 0 || h <= 0
        || maxWidth <= 0.0f || maxHeight <= 0.0f) {
        return;
    }
    float scale = std::min(maxWidth / static_cast<float>(w), maxHeight / static_cast<float>(h));
    float drawnWidth = w * scale;
    float drawnHeight = h * scale;
    if (centered) {
        x += (maxWidth - drawnWidth) / 2.0f;
        y += (maxHeight - drawnHeight) / 2.0f;
    }
    if (backed && style_.imageBackgroundAlpha > 0.0f) {
        float margin = fontSize() * 0.15f;
        float backTop = std::max(y - margin, clipTop);
        float backBottom = std::min(y + drawnHeight + margin, clipBottom);
        if (backBottom > backTop) {
            painter_.rect(x - margin, backTop, drawnWidth + margin * 2.0f, backBottom - backTop,
                          style_.imageBackground, style_.imageBackgroundAlpha);
        }
    }
    // Only the part between clipTop and clipBottom, e.g. while it's scrolled part way out
    float shownTop = std::max(y, clipTop);
    float shownBottom = std::min(y + drawnHeight, clipBottom);
    if (shownBottom - shownTop < 1.0f) {
        return;
    }
    if (shownTop == y && shownBottom == y + drawnHeight) {
        painter_.texture(picture, x, y, drawnWidth, drawnHeight, 1.0f);
        return;
    }
    SDL_Rect source{ 0, static_cast<int>(std::lround((shownTop - y) / scale)), w,
                     std::max(1, static_cast<int>(std::lround((shownBottom - shownTop) / scale))) };
    source.h = std::min(source.h, h - source.y);
    painter_.texture(picture, x, shownTop, drawnWidth, source.h * scale, 1.0f, &source);
}

namespace
{
    // The pinned bar: room above its buttons (for the line over it), and buttons' padding, in font sizes
    constexpr float barGapAbove = 0.45f;
    constexpr float buttonPadding = 0.8f;
    constexpr float buttonGap = 0.5f;
}

std::vector<std::string> FormWidget::barQuestion(const Field& field, float width)
{
    std::string question = model_ ? Forms::confirmText(field, *model_) : field.confirm;
    return Forms::confirmationLines(question, width / noteScale, [&](const std::string& text) { return painter_.textWidth(text, fontSize()); });
}

float FormWidget::barHeight()
{
    if (bar_.empty()) {
        return 0.0f;
    }
    const float size = fontSize();
    std::vector<float> widths;
    for (const BarButton& button : bar_) {
        widths.push_back(painter_.textWidth(button.field->label, size) + size * buttonPadding * 2.0f);
    }
    std::vector<Forms::BarSlot> slots = Forms::layoutBar(widths, contentWidth(), size * buttonGap);
    int lines = slots.empty() ? 0 : slots.back().line + 1;
    bool asking = barFocus_ >= 0 && confirm_.armed() == bar_[barFocus_].field;
    size_t questionLines = asking ? barQuestion(*bar_[barFocus_].field, contentWidth()).size() : 0;
    return Forms::barHeight(lines, questionLines, rowHeight(), size * barGapAbove);
}

void FormWidget::drawBar(float barTop, float left, float width, float padding)
{
    if (bar_.empty()) {
        return;
    }
    const float size = fontSize();
    const float row = rowHeight();
    const float line = std::max(1.0f, size * 0.04f);
    // A line between the rows and the bar
    if (style_.separatorAlpha > 0.0f) {
        painter_.rect(left - padding / 2.0f, barTop + size * barGapAbove * 0.35f, width + padding, line, style_.separator,
                      style_.separatorAlpha);
    }
    float y = barTop + size * barGapAbove;
    // The question of a button waiting for confirmation, over the bar
    const Field* armed = confirm_.armed();
    if (barFocus_ >= 0 && armed == bar_[barFocus_].field) {
        float noteSize = size * noteScale;
        for (const std::string& questionLine : barQuestion(*armed, width)) {
            painter_.textWith(errorFont_, questionLine, left, y + (row - noteSize) / 2.0f,
                              width, noteSize, 1.0f);
            y += row;
        }
    }
    std::vector<float> widths;
    for (const BarButton& button : bar_) {
        widths.push_back(painter_.textWidth(button.field->label, size) + size * buttonPadding * 2.0f);
    }
    std::vector<Forms::BarSlot> slots = Forms::layoutBar(widths, width, size * buttonGap);
    // The back button at the right end, where it is on every screen
    if (!slots.empty() && bar_.back().field == &backField_) {
        slots.back().x = std::max(slots.back().x, width - slots.back().width);
    }
    for (size_t i = 0; i < bar_.size(); i++) {
        const BarButton& button = bar_[i];
        const Forms::BarSlot& slot = slots[i];
        float x = left + slot.x;
        float boxY = y + slot.line * row + row * 0.08f;
        float boxH = row * 0.84f;
        hits_.push_back({x, boxY, slot.width, boxH, barHit + static_cast<int>(i)});
        bool focused = static_cast<int>(i) == barFocus_;
        if (focused) {
            if (focusImage_) {
                ViewInfo& view = focusImage_->baseViewInfo;
                view.X = x;
                view.Y = boxY;
                view.Width = slot.width;
                view.Height = boxH;
                view.Alpha = baseViewInfo.Alpha;
                view.Monitor = baseViewInfo.Monitor;
                view.Layout = baseViewInfo.Layout;
                focusImage_->draw();
            }
            else {
                painter_.rect(x, boxY, slot.width, boxH, style_.focusBackground, style_.focusBackgroundAlpha);
            }
            if (armed == button.field && style_.confirmBackgroundAlpha > 0.0f) {
                painter_.rect(x, boxY, slot.width, boxH, style_.confirmBackground, style_.confirmBackgroundAlpha);
            }
        }
        else if (style_.buttonAlpha > 0.0f) {
            painter_.rect(x, boxY, slot.width, boxH, style_.button, style_.buttonAlpha);
        }
        // Dimmed when it can't run now (why shows in the hints while it's focused)
        float alpha = button.enabled && button.problem.empty() ? 1.0f : style_.disabledAlpha;
        float textWidth = painter_.textWidth(button.field->label, size);
        float textX = x + std::max(0.0f, (slot.width - textWidth) / 2.0f);
        painter_.text(button.field->label, textX, boxY + (boxH - size) / 2.0f, slot.width, size, focused, focused ? std::max(alpha, 0.6f) : alpha);
    }
}

void FormWidget::draw()
{
    Component::draw();
    hits_.clear();
    justFinishedEditing_ = false;
    if (!form_ || !model_ || !painter_.hasFont() || baseViewInfo.Alpha <= 0.0f) {
        return;
    }

    // Rebuilt after input, when the model says something changed, and now and then
    if (model_->generation() != generation_) {
        // Something was written (e.g. a game's artwork): pictures check their files once
        pictures_.recheck();
    }
    if (stale_ || model_->generation() != generation_ || SDL_GetTicks() - builtAt_ >= refreshMs) {
        buildRows();
    }
    pictures_.beginFrame(thumbnailsPerFrame);
    painter_.begin(baseViewInfo);

    const float size = fontSize();
    const float padding = size * 0.6f;
    const float left = baseViewInfo.XRelativeToOrigin() + padding;
    const float top = baseViewInfo.YRelativeToOrigin() + padding;
    const float width = contentWidth();
    const float height = (baseViewInfo.Height > 0 ? baseViewInfo.Height
        : static_cast<float>(page.getLayoutHeightByMonitor(baseViewInfo.Monitor)) - baseViewInfo.Y) - padding * 2.0f;
    const float row = rowHeight();
    const float hintsHeight = style_.showHints ? row : 0.0f;
    const float statusHeight = statusLines_.size() * row;
    const float pinnedHeight = barHeight();
    const float visible = height - hintsHeight - statusHeight - pinnedHeight;
    const float textOffset = (row - size) / 2.0f;
    const float inset = std::max(0.0f, style_.textInset < 0 ? size * 0.35f : style_.textInset);
    const float textLeft = left + inset;
    const float textWidth = std::max(0.0f, width - inset);
    const float valueX = left + labelWidth() + inset;
    const float valueWidth = std::max(0.0f, width - labelWidth() - inset);
    const float gap = size * 0.5f;
    const float scale = pixelScale();

    pageRows_ = std::max(1, static_cast<int>(visible / row) - 1);
    keepFocusVisible(visible);

    // A multi-line field being edited scrolls within its rows to keep the cursor
    // in view, and the form scrolls to keep the cursor's row in view too (on a
    // short page the field may be taller than what's shown)
    if (editingMultiline() && focus_ >= 0) {
        const std::vector<Forms::TextLine>& lines = layout(edit_.text, multilineWidth(*focusedField_));
        int cursorLine = static_cast<int>(Forms::lineAt(lines, edit_.cursor));
        int span = std::max(1, focusedField_->rows);
        editTopLine_ = std::clamp(editTopLine_, cursorLine - span + 1, cursorLine);
        editTopLine_ = std::clamp(editTopLine_, 0, std::max(0, static_cast<int>(lines.size()) - span));
        float caretTop = (focus_ + cursorLine - editTopLine_) * row;
        if (caretTop < scroll_) {
            scroll_ = caretTop;
        }
        else if (caretTop + row > scroll_ + visible) {
            scroll_ = caretTop + row - visible;
        }
    }

    const float line = std::max(1.0f, size * 0.04f);   // separators
    const Field* armed = confirm_.armed();

    auto drawHighlight = [&](float y, float h) {
        if (focusImage_) {
            ViewInfo& view = focusImage_->baseViewInfo;
            view.X = left - padding / 2.0f;
            view.Y = y;
            view.Width = width + padding;
            view.Height = h;
            view.Alpha = baseViewInfo.Alpha;
            view.Monitor = baseViewInfo.Monitor;
            view.Layout = baseViewInfo.Layout;
            focusImage_->draw();
        }
        else {
            painter_.rect(left - padding / 2.0f, y, width + padding, h, style_.focusBackground, style_.focusBackgroundAlpha);
        }
    };
    // The focused multi-line field: one highlight over all its rows, cut to the
    // rows in view (it may be taller than the page shows)
    bool groupHighlight = focus_ >= 0 && rows_[focus_].kind == RowKind::Field && isMultiline(rows_[focus_].field);
    if (groupHighlight) {
        float from = 1e9f;
        float to = -1e9f;
        for (size_t i = static_cast<size_t>(focus_); i < rows_.size() && (i == static_cast<size_t>(focus_) || rows_[i].kind == RowKind::TextLine); i++) {
            float y = top + i * row - scroll_;
            if (y >= top + (!rows_.empty() && rows_[0].kind == RowKind::Title ? row : 0) - 0.5f && y + row <= top + visible + 0.5f) {   // the rows drawn, as below
                from = std::min(from, y);
                to = std::max(to, y + row);
            }
        }
        if (to > from) {
            drawHighlight(from, to - from);
        }
    }

    for (size_t i = 0; i < rows_.size(); i++) {
        const Row& r = rows_[i];
        float y = r.kind == RowKind::Title ? top : top + i * row - scroll_;
        // A row shows when all of it is in view, and a picture also when its
        // first row has scrolled out the top but some of the rest hasn't
        float rowsHeight = r.kind == RowKind::Image ? r.span * row : row;
        float contentTop = top + (!rows_.empty() && rows_[0].kind == RowKind::Title && r.kind != RowKind::Title ? row : 0);
        bool inView = y >= contentTop - 0.5f && y + row <= top + visible + 0.5f;
        bool partlyAbove = r.kind == RowKind::Image && y < contentTop - 0.5f && y + rowsHeight >= contentTop + row * 0.5f;
        if (!inView && !partlyAbove) {
            continue;
        }
        if (inView && (r.focusable || (r.kind == RowKind::Field && r.field && isInteractive(r.field->type)))) hits_.push_back({left - padding / 2.0f, y, width + padding, row, static_cast<int>(i)});
        if (inView && r.kind == RowKind::TextLine && r.field) {
            int fieldRow = rowOf(r.field, "");
            if (fieldRow >= 0) hits_.push_back({left - padding / 2.0f, y, width + padding, row, fieldRow});
        }
        bool focused = static_cast<int>(i) == focus_;
        bool confirming = focused && armed && r.field == armed;
        float textY = y + textOffset;
        // A multi-line field's further lines are highlighted with it (drawn above, as one block)
        bool highlighted = focused || (r.kind == RowKind::TextLine && focus_ >= 0 && rows_[focus_].field == r.field
                                       && rows_[focus_].kind == RowKind::Field);

        if (focused) {
            if (!groupHighlight) {
                drawHighlight(y, row);
            }
            if (confirming && style_.confirmBackgroundAlpha > 0.0f) {
                painter_.rect(left - padding / 2.0f, y, width + padding, row, style_.confirmBackground, style_.confirmBackgroundAlpha);
            }
        }
        else if (r.kind == RowKind::Item && picker_.isMarked(r.pick)) {
            // A picker's chosen row stays highlighted, fainter than focus
            painter_.rect(left - padding / 2.0f, y, width + padding, row, style_.focusBackground, style_.focusBackgroundAlpha * 0.5f);
        }

        switch (r.kind) {
        case RowKind::Title: {
            // The path to this screen, "Manage > Launchers > Add a launcher": the
            // screens before it fainter, each going back there when clicked
            const float titleSize = size * 1.3f;
            const float titleNeeds = painter_.textWidth(r.text, titleSize);
            const float separator = painter_.textWidth(crumbSeparator, titleSize);
            const float ellipsis = painter_.textWidth("...", titleSize);
            std::vector<float> crumbWidths;
            float pathNeeds = titleNeeds;
            for (const std::string& crumb : crumbs_) {
                crumbWidths.push_back(painter_.textWidth(crumb, titleSize));
                pathNeeds += crumbWidths.back() + separator;
            }
            std::string detail = r.detail.empty() ? titleStatus_ : r.detail;
            if (pathNeeds + painter_.textWidth(detail, size * noteScale) + gap > width) {
                const std::string suffix = " changes apply after it reloads";
                size_t at = detail.find(suffix);
                if (at != std::string::npos) detail.replace(at, suffix.size(), " changes waiting");
                else if (detail == "1 change applies after it reloads") detail = "1 change waiting";
            }
            FontManager* titleFont = severityFont(titleSeverity_, infoFont_);
            float pathWidth = width;
            if (!detail.empty()) {
                // The title's detail on the right, smaller, as much as the path leaves
                const float detailSize = size * noteScale;
                float detailNeeds = painter_.textWidthWith(titleFont, detail, detailSize);
                Forms::RowSplit split = Forms::splitRow(pathNeeds, detailNeeds, width, gap, 0.6f);
                painter_.textWith(titleFont, detail, left + width - std::min(detailNeeds, split.detail),
                                  y + (row - detailSize) / 2.0f, split.detail, detailSize, 1.0f);
                pathWidth = split.label;
            }
            Forms::CrumbFit fit = Forms::fitCrumbs(crumbWidths, titleNeeds, separator, ellipsis, pathWidth);
            const float titleY = y + (row - titleSize) / 2.0f;
            float x = left;
            auto faint = [&](const std::string& text, float textWidth) {
                // A little extra room: measured exactly, it mustn't end in "..."
                painter_.text(text, x, titleY, textWidth + 1.0f, titleSize, false, style_.crumbAlpha);
                x += textWidth;
            };
            if (fit.ellipsis) {
                faint("...", ellipsis);
                faint(crumbSeparator, separator);
            }
            for (size_t c = fit.first; c < crumbs_.size(); c++) {
                hits_.push_back({x, y, crumbWidths[c] + separator, row, crumbHit + static_cast<int>(c)});
                faint(crumbs_[c], crumbWidths[c]);
                faint(crumbSeparator, separator);
            }
            painter_.text(r.text, x, titleY, fit.title, titleSize, false, 1.0f);
            break;
        }
        case RowKind::Header: {
            float headerSize = size * noteScale;
            painter_.textWith(headerFont_, r.text, textLeft, y + (row - headerSize) / 2.0f, textWidth, headerSize, style_.headerAlpha);
            if (!r.columnWidths.empty()) {
                float x = textLeft + r.columnWidths[0];
                float cg = style_.columnGap < 0 ? size * 1.5f : style_.columnGap;
                for (size_t c = 0; c < r.columns.size(); ++c) {
                    x += cg;
                    painter_.textWith(headerFont_, r.columns[c], x, y + (row - headerSize) / 2.0f, r.columnWidths[c + 1], headerSize, style_.headerAlpha);
                    x += r.columnWidths[c + 1];
                }
            }
            if (style_.separatorAlpha > 0.0f) {
                painter_.rect(left, y + row - line, width, line, style_.separator, style_.separatorAlpha);
            }
            break;
        }
        case RowKind::Note: {
            // isError marks a question that needs an answer, e.g. a confirmation
            float noteSize = size * noteScale;
            float noteY = y + (row - noteSize) / 2.0f;
            float noteX = r.indent ? valueX : textLeft;
            float noteWidth = r.indent ? valueWidth : textWidth;
            if (r.isError) {
                painter_.textWith(errorFont_, r.text, noteX, noteY, noteWidth, noteSize, 1.0f);
            }
            else if (r.severity != Forms::Severity::None) {
                // A warning, a problem or good news reads at full strength in its color
                painter_.textWith(severityFont(r.severity, nullptr), r.text, noteX, noteY, noteWidth, noteSize, 1.0f);
            }
            else {
                painter_.text(r.text, noteX, noteY, noteWidth, noteSize, false, style_.noteAlpha);
            }
            break;
        }
        case RowKind::Value:
            if (r.field) {
                painter_.text(r.field->label, textLeft, textY, std::max(0.0f, labelWidth() - gap - inset), size, false, 1.0f);
            }
            painter_.textWith(severityFont(r.severity, nullptr), r.text, valueX, textY, valueWidth, size, 1.0f);
            break;
        case RowKind::Item: {
            float x = textLeft;
            if (r.thumbnail) {
                float thumbWidth = row * 1.4f;
                float thumbHeight = row * 0.84f;
                float thumbY = y + row * 0.08f;
                if (style_.imageBackgroundAlpha > 0.0f) {
                    // The same box on every row, so the names line up and a missing picture shows as a gap
                    painter_.rect(x, thumbY, thumbWidth, thumbHeight, style_.imageBackground, style_.imageBackgroundAlpha);
                }
                if (!r.image.empty()) {
                    SDL_Texture* thumbnail = pictures_.get(r.image, static_cast<int>(thumbWidth * scale),
                                                           static_cast<int>(thumbHeight * scale), false);
                    drawPicture(thumbnail, x, thumbY, thumbWidth, thumbHeight, true, false);
                }
                x += thumbWidth + gap;
            }
            // On a picker, rows that can be chosen leave room for the mark ("*") of the chosen one
            float markWidth = 0.0f;
            if (picker_.active() && !r.pick.empty()) {
                markWidth = painter_.textWidth("* ", size);
                if (picker_.isMarked(r.pick)) {
                    painter_.text("*", x, textY, markWidth, size, focused, 1.0f);
                }
                x += markWidth;
            }
            if (!r.columnWidths.empty()) {
                painter_.text(r.text, x, textY, std::max(0.0f, r.columnWidths[0] - markWidth), size, focused, 1.0f);
                x = textLeft + r.columnWidths[0];
                float cg = style_.columnGap < 0 ? size * 1.5f : style_.columnGap;
                for (size_t c = 1; c < r.columnWidths.size(); ++c) {
                    x += cg;
                    if (c <= r.columns.size()) {
                        bool last = c + 1 == r.columnWidths.size();
                        painter_.textWith(last ? severityFont(r.severity, detailFont_) : detailFont_, r.columns[c - 1], x, textY, r.columnWidths[c], size, last && r.severity != Forms::Severity::None ? 1.0f : style_.rowDetailAlpha);
                    }
                    x += r.columnWidths[c];
                }
                break;
            }
            // A row standing for a screen to go to ends in the link marker, as a link does
            float right = left + width;
            if (r.link && !style_.linkMarker.empty()) {
                float markerWidth = painter_.textWidthWith(detailFont_, style_.linkMarker, size);
                if (focused) {
                    painter_.text(style_.linkMarker, right - markerWidth, textY, markerWidth, size, true, 1.0f);
                }
                else {
                    painter_.textWith(detailFont_, style_.linkMarker, right - markerWidth, textY, markerWidth, size, style_.rowDetailAlpha);
                }
                right -= markerWidth + gap;
            }
            // The detail on the right, as wide as it needs up to about half the row
            // when the label needs the room; whichever doesn't fit ends in "..."
            float available = right - x;
            FontManager* detailFont = severityFont(r.severity, detailFont_);
            float detailAlpha = r.severity == Forms::Severity::None ? style_.rowDetailAlpha : 1.0f;
            float detailNeeds = r.detail.empty() ? 0.0f : painter_.textWidthWith(detailFont, r.detail, size);
            Forms::RowSplit split = Forms::splitRow(painter_.textWidthWith(nullptr, r.text, size), detailNeeds, available, gap);
            if (split.detail > 0.0f) {
                float detailX = right - std::min(detailNeeds, split.detail);
                painter_.textWith(detailFont, r.detail, detailX, textY, split.detail, size, detailAlpha);
            }
            painter_.text(r.text, x, textY, split.label, size, focused, 1.0f);
            // A line between this and the next row of the list
            if (style_.separatorAlpha > 0.0f && i + 1 < rows_.size() && rows_[i + 1].kind == RowKind::Item && rows_[i + 1].field == r.field) {
                painter_.rect(left, y + row - line / 2.0f, width, line, style_.separator, style_.separatorAlpha * 0.6f);
            }
            break;
        }
        case RowKind::Progress: {
            auto progress = Forms::parseProgress(r.value);
            float x = r.field->label.empty() ? textLeft : valueX;
            float w = r.field->label.empty() ? width : valueWidth;
            float h = row * std::clamp(style_.progressHeight, 0.0f, 1.0f);
            float barY = y + (row - h) / 2.0f;
            if (!r.field->label.empty()) painter_.text(r.field->label, textLeft, textY, std::max(0.0f, labelWidth() - inset), size, false, 1.0f);
            painter_.rect(x, barY, w, h, style_.progressBackground, style_.progressBackgroundAlpha);
            float start = 0.0f, fill = progress.fraction;
            if (progress.kind == Forms::ProgressKind::Busy) { fill = 0.25f; start = (SDL_GetTicks() % 1500) / 1500.0f * (1.0f - fill); }
            painter_.rect(x + start * w, barY, fill * w, h, style_.progress, style_.progressAlpha);
            break;
        }
        case RowKind::Image: {
            const Field& field = *r.field;
            bool labelled = !field.label.empty();
            if (labelled && inView) {
                painter_.text(field.label, textLeft, textY, std::max(0.0f, labelWidth() - gap - inset), size, false, 1.0f);
            }
            // Loaded at the size addImage asked for; cut off where its rows are scrolled out
            float boxWidth = labelled ? valueWidth : width;
            SDL_Texture* picture = pictures_.get(r.image, static_cast<int>(boxWidth * scale),
                                                 static_cast<int>(r.span * row * scale), true);
            drawPicture(picture, labelled ? valueX : left, y + row * 0.1f, boxWidth, rowsHeight - row * 0.2f, false, true,
                        contentTop, top + visible);
            break;
        }
        case RowKind::Spacer:
            break;
        case RowKind::TextLine:
            drawTextLine(r, r.field->label.empty() ? textLeft : valueX, textY, highlighted, r.enabled ? 1.0f : style_.disabledAlpha);
            break;
        case RowKind::Field: {
            const Field& field = *r.field;
            // A button that can't run now is dimmed too; why shows in the hints while it's focused
            float alpha = r.enabled && r.problem.empty() ? 1.0f : style_.disabledAlpha;
            if (focused && !r.problem.empty()) {
                alpha = std::max(alpha, 0.6f);
            }
            bool isLink = field.type == FieldType::Link;
            const float markerWidth = isLink && !style_.linkMarker.empty() ? painter_.textWidthWith(detailFont_, style_.linkMarker, size) : 0.0f;
            // A link without a status or a button has nothing beside its label,
            // so the label has the row up to the link marker, not just the label column
            const bool labelAlone = (isLink || field.type == FieldType::Button) && r.value.empty() && field.hint.empty();
            const float labelRoom = labelAlone ? width - inset - (markerWidth > 0.0f ? markerWidth + gap : 0.0f)
                                               : labelWidth() - gap - inset;
            painter_.text(field.label, textLeft, textY, std::max(0.0f, labelRoom), size, focused, alpha);
            if (isMultiline(&field)) {
                drawTextLine(r, field.label.empty() ? textLeft : valueX, textY, focused, alpha);
                break;
            }
            float fieldValueWidth = valueWidth;
            if (markerWidth > 0.0f) {
                if (focused) {
                    painter_.text(style_.linkMarker, left + width - markerWidth, textY, markerWidth, size, true, alpha);
                }
                else {
                    painter_.textWith(detailFont_, style_.linkMarker, left + width - markerWidth, textY, markerWidth, size, style_.rowDetailAlpha * alpha);
                }
                fieldValueWidth -= markerWidth + gap;
            }
            bool editingThis = editing_ && focused;
            std::string value = r.value;
            if (editingThis) {
                // Keep the cursor ("_") in view while typing, e.g. at the end of a
                // long path, and as much after it as fits
                size_t cursor = std::min(edit_.cursor, edit_.text.size());
                value = painter_.tail(edit_.text.substr(0, cursor) + "_", valueWidth, size);
                float rest = valueWidth - painter_.textWidth(value, size);
                if (cursor < edit_.text.size() && rest > 0.0f) {
                    value += painter_.fit(nullptr, edit_.text.substr(cursor), rest, size);
                }
            }
            else if (focused && (field.type == FieldType::Number || field.type == FieldType::Choice)) {
                // The arrows stay when the value is too long
                float arrows = painter_.textWidth("<  >", size);
                value = "< " + painter_.fit(nullptr, value, fieldValueWidth - arrows, size) + " >";
            }
            if (value.empty() && !field.hint.empty() && !editingThis) {
                painter_.text(field.hint, valueX, textY, fieldValueWidth, size, false, style_.noteAlpha * alpha);
            }
            else if (isLink && r.severity != Forms::Severity::None) {
                // A warning about what the link opens keeps its color, focused or not
                painter_.textWith(severityFont(r.severity, detailFont_), value, valueX, textY, fieldValueWidth, size, alpha);
            }
            else if (isLink && !focused) {
                // A link's status reads like a result's detail
                painter_.textWith(detailFont_, value, valueX, textY, fieldValueWidth, size, style_.rowDetailAlpha * alpha);
            }
            else {
                painter_.text(value, valueX, textY, fieldValueWidth, size, focused, alpha);
            }
            break;
        }
        }
    }

    // The pinned action bar under the rows, always in view
    drawBar(top + visible, left, width, padding);

    // The last result or warning stays in view above the hints; the rows'
    // visible height leaves room for it, so it never covers the focused row
    float statusY = top + visible + pinnedHeight;
    // infoColor when nothing happened; without one, the normal text colour (a null font)
    FontManager* statusFont = statusKind_ == Forms::StatusKind::Error ? errorFont_
                            : statusKind_ == Forms::StatusKind::Info  ? infoFont_
                                                                      : statusFont_;
    for (const std::string& statusLine : statusLines_) {
        painter_.textWith(statusFont, statusLine, left, statusY + textOffset, width, size, 1.0f);
        statusY += row;
    }
    if (pickerField_) {
        auto geometry = Forms::pickerGeometry(top + (!rows_.empty() && rows_[0].kind == RowKind::Title ? row : 0), visible - (!rows_.empty() && rows_[0].kind == RowKind::Title ? row : 0), row, static_cast<int>(pickerOptions_.size()), top + rowOf(pickerField_, "") * row - scroll_);
        pickerVisible_ = geometry.visible;
        pickerTop_ = Forms::pickerScroll(pickerSelection_, pickerTop_, static_cast<int>(pickerOptions_.size()), pickerVisible_);
        float panelHeight = geometry.height;
        float panelTop = geometry.top;
        float panelLeft = left - padding / 2.0f;
        float panelWidth = width + padding;
        painter_.rect(panelLeft, panelTop, panelWidth, panelHeight, style_.pickerBackground, style_.pickerBackgroundAlpha);
        SDL_Color frame = style_.separatorAlpha > 0.0f ? style_.separator : style_.pickerFrame;
        float frameAlpha = style_.separatorAlpha > 0.0f ? style_.separatorAlpha : 0.25f;
        painter_.rect(panelLeft, panelTop, panelWidth, line, frame, frameAlpha);
        painter_.rect(panelLeft, panelTop + panelHeight - line, panelWidth, line, frame, frameAlpha);
        painter_.rect(panelLeft, panelTop, line, panelHeight, frame, frameAlpha);
        painter_.rect(panelLeft + panelWidth - line, panelTop, line, panelHeight, frame, frameAlpha);
        hits_.clear();
        for (int i = 0; i < pickerVisible_; ++i) {
            int index = pickerTop_ + i;
            float y = panelTop + i * row;
            if (index == pickerSelection_) drawHighlight(y, row);
            painter_.text(pickerOptions_[index].second, left + inset, y + textOffset, std::max(0.0f, width - inset), size, false, 1.0f);
            hits_.push_back({left - padding / 2, y, width + padding, row, optionHit + index});
        }
    }
    if (style_.showHints) {
        // One line, piece by piece: a piece in a font of its own (a reason, the
        // jump to Save after a change) reads at full strength
        const float hintSize = size * noteScale;
        const float hintY = top + height - hintsHeight + (row - hintSize) / 2.0f;
        const float spacing = painter_.textWidth("   ", hintSize);
        float x = left;
        auto parts = hintParts();
        HintPart information;
        bool hasInformation = !parts.empty() && parts.back().priority < 0;
        if (hasInformation) {
            information = parts.back();
            parts.pop_back();
        }
        std::vector<float> widths;
        std::vector<int> priorities;
        for (const HintPart& part : parts) {
            widths.push_back(painter_.textWidthWith(part.font, part.text, hintSize));
            priorities.push_back(part.priority);
        }
        for (int index : Forms::fitHints(widths, priorities, width, spacing,
            hasInformation && information.priority == -2
                ? std::min(width, std::min(painter_.textWidthWith(information.font, information.text, hintSize),
                    painter_.textWidthWith(information.font, "Reason: unavailable...", hintSize)) + spacing) : 0.0f)) {
            const HintPart& part = parts[index];
            float room = left + width - x;
            if (room <= 0.0f) {
                break;
            }
            float alpha = part.font ? 1.0f : style_.noteAlpha;
            if (part.back)
                hits_.push_back({x, hintY, std::min(room, widths[index]), hintSize, -2});
            painter_.textWith(part.font, part.text, x, hintY, room, hintSize, alpha);
            x += painter_.textWidthWith(part.font, part.text, hintSize) + spacing;
        }
        if (hasInformation && x < left + width) {
            painter_.textWith(information.font, information.text, x, hintY, left + width - x,
                              hintSize, information.font ? 1.0f : style_.noteAlpha);
        }
    }
}
