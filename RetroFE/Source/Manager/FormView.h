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

#include "../Forms/Form.h"
#include "../Graphics/Component/TextureCache.h"
#include <SDL2/SDL.h>
#include <optional>
#include <string>
#include <vector>

// Draws any form with Dear ImGui. Call draw() between ImGui::Begin and End.
class FormView
{
public:
    void setScale(float scale) { scale_ = scale; }

    // Where <image> fields are loaded; they're drawn only once this is set
    void setRenderer(SDL_Renderer* renderer);

    // Frees the images loaded so far, before the renderer goes
    void freeImages();

    // The same at the start of the next draw(), for when the screen changes
    // during a frame whose draw data still uses them
    void discardImages() { discard_ = true; }

    // A new screen: forgets the text being edited and any button waiting for confirmation
    void reset(const Forms::Focus& focus = {});
    Forms::Focus focus() const { return focus_; }

    // Disarms a button waiting for confirmation; false if none was
    bool cancelConfirm();

    // The screen was opened to pick a value (Forms::Picker); call after reset().
    // Select on a row with a pick value marks it; the manager draws Apply.
    void setPicker(const std::string& pickFor, const std::string& current, const std::string& marked = {})
    {
        picker_.open(pickFor, current, marked);
    }
    const Forms::Picker& picker() const { return picker_; }
    // Why Apply can't run, from the rows last drawn; "" when it can
    std::string applyProblem() const { return picker_.applyProblem(shownPicks_); }

    void draw(const Forms::Form& form, Forms::Model& model);

    // Runs a requested file or folder picker. They block, so call this
    // outside rendering.
    void update(SDL_Window* window, Forms::Model& model);

    // The result of the action run since the last call, or a link or result
    // asking to open a form (Result::open), if any
    std::optional<Forms::Model::Result> takeResult();

    // What holds an automatic reload here (Manager::ReloadHold): a button
    // waiting for its confirmation, a text field being typed in, a dropdown
    // open when last drawn
    bool confirmationArmed() const { return confirm_.armed() != nullptr; }
    bool isEditing() const { return editing_ != nullptr; }
    bool dropdownOpen() const { return dropdownOpen_; }

private:
    struct Browse
    {
        std::string bind;
        bool folder = false;
        std::string title;
        std::string filterName;
        std::string pattern;
        bool picks = false;   // the field's pick="yes": on a picker, the file chosen is what it picks
    };

    void drawFields(const std::vector<Forms::Field>& fields, Forms::Model& model);
    void drawField(const Forms::Field& field, Forms::Model& model);
    void drawPath(const Forms::Field& field, Forms::Model& model, bool folder);
    void drawButton(const Forms::Field& field, Forms::Model& model, bool inRow);
    void drawResults(const Forms::Field& field, Forms::Model& model);
    void drawLink(const Forms::Field& field, Forms::Model& model);
    std::string pickMark(const Forms::Row& row) const;
    void drawImage(const Forms::Field& field, Forms::Model& model);
    void drawNotes(const Forms::Field& field, Forms::Model& model);
    void label(const Forms::Field& field);
    bool inputText(const Forms::Field& field, Forms::Model& model, float width);
    void open(const std::string& form, const Forms::Params& params, bool keepParams);
    float labelWidth() const { return 170.0f * scale_; }

    const Forms::Form* form_ = nullptr;
    Forms::Focus focus_;
    bool initialFocus_ = false;
    int initialField_ = -1;
    float scale_ = 1.0f;
    TextureCache pictures_;
    bool discard_ = false;
    unsigned generation_ = 0;   // the model's when last drawn: a new one rechecks pictures' files
    Forms::Confirm confirm_;
    Forms::Picker picker_;
    std::vector<std::string> shownPicks_;     // the pick values of the rows drawn
    const Forms::Field* editing_ = nullptr;   // the text field being edited
    bool dropdownOpen_ = false;
    std::string editBuffer_;
    std::string editOriginal_;
    std::optional<Browse> browse_;
    std::optional<Forms::Model::Result> result_;
};
