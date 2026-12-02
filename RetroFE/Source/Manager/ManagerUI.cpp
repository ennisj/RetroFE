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
#include "ManagerUI.h"
#include "../Control/UserInput.h"
#include "../Utility/MousePolicy.h"
#include "../SDL.h"
#include <thread>
#include "FileDialog.h"
#include "Setup.h"
#include "Browser/BrowserProvider.h"
#include "Emulators/Launchers.h"
#include "Controls/app/PadInputs.h"
#include "Themes/ThemeProvider.h"
#include "Themes/app/ThemeEditorScreen.h"
#include "../Builtin/Builtin.h"
#include "../Database/Configuration.h"
#include "../Database/GlobalOpts.h"
#include "../Graphics/LayoutPages.h"
#include "../Graphics/Page.h"
#include "../Graphics/PageBuilder.h"
#include "../Utility/Log.h"
#include "../Utility/Utils.h"
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace
{
    // The form the Settings key opens
    constexpr const char* settingsForm = "settings";

    // A screen opened as a picker (Forms::Picker): the binding it fills, and
    // the value that binding had when it opened
    constexpr const char* pickForParam = "pickFor";
    constexpr const char* pickValueParam = "pickValue";

    std::string paramOf(const Navigator::Frame& frame, const std::string& name)
    {
        auto found = frame.params.find(name);
        return found == frame.params.end() ? "" : found->second;
    }
}

// The recipes' steps as a person would take them in this window: a screen is
// opened over the hub (so the crumbs and Back work afterwards), a value set
// shows in its field, an action's result is handled as a press's would be.
// One static object, pointing at the ManagerUI of the moment, since the
// session's runner keeps it across RetroFE's reloads.
class ManagerUI::AutomationTarget : public Automation::Target
{
public:
    ManagerUI* ui = nullptr;

    std::string open(const std::string& form, const Forms::Params& params) override
    {
        if (!ui || !ui->open_) {
            return "Manage isn't open.";
        }
        if (!ui->form(form)) {
            return "There's no screen called " + form + ".";
        }
        // Leaving drops what the screens open now haven't saved, as leaving
        // a second time after the warning does
        if (ui->screen_ && !ui->screen_->leaving().empty()) {
            ui->screen_->discard();
        }
        for (const Navigator::Frame& frame : ui->nav_.frames()) {
            const Manager::Screen screen{ frame.form, frame.params };
            if (!ui->model_.leaving(screen).empty()) {
                ui->model_.discard(screen);
            }
        }
        ui->launchReturn_.reset();
        ui->browserOpening_.reset();
        ui->nav_.open("manage");
        if (form != "manage") {
            ui->nav_.push(form, params, {});
        }
        ui->show();
        return "";
    }

    void set(const std::string& key, const std::string& value) override
    {
        if (!ui) {
            return;
        }
        const std::string before = ui->model_.get(key);
        ui->model_.set(key, value);
        if (ui->widget_) {
            // The field set is where the person would be
            ui->widget_->focusOn(key);
            if (ui->model_.get(key) != before) ui->widget_->markEdited();
            ui->widget_->invalidate();
        }
    }

    std::string get(const std::string& key) override
    {
        return ui ? ui->model_.get(key) : "";
    }

    Forms::Rows rows(const std::string& key, size_t limit) override
    {
        return ui ? ui->model_.rows(key, limit) : Forms::Rows{};
    }

    std::string actionProblem(const std::string& action) override
    {
        return ui ? ui->model_.actionProblem(action) : "Manage isn't open.";
    }

    Forms::Model::Result runAction(const std::string& action) override
    {
        if (!ui) {
            return {};
        }
        if (ui->widget_) ui->widget_->focusOn(action);
        Forms::Model::Result result = ui->model_.runAction(action);
        ui->handleResult(result);
        if (ui->widget_) ui->widget_->invalidate();
        return result;
    }

    bool backgroundWork() override
    {
        return ui && (ui->model_.backgroundWork() || (ui->screen_ && ui->screen_->backgroundWork()) || ui->browserOpening_
                      || (ui->library_ && ui->library_->status().state == Library::Indexer::State::Building));
    }

    // What the screen says (its status line), then its messages and statuses as the model has them
    std::vector<std::pair<std::string, std::string>> notes() override
    {
        std::vector<std::pair<std::string, std::string>> result;
        if (!ui) {
            return result;
        }
        if (!ui->status_.empty()) {
            result.emplace_back("shown", ui->status_);
        }
        for (auto& note : Automation::ModelTarget(ui->model_).notes()) {
            result.push_back(std::move(note));
        }
        return result;
    }
};

ManagerUI::AutomationTarget& ManagerUI::automationTarget()
{
    static AutomationTarget target;
    return target;
}

ManagerUI::ManagerUI(Configuration& config, UserInput& input)
    : config_(config)
    , model_(config)
    , input_(input)
{
    // Setup reads firstCollection as RetroFE uses it (command-line overrides included)
    Setup::setConfiguration(&config_);
    afterReload_.started();   // what the last RetroFE kept for after its reload is this one's
    automationTarget().ui = this;   // recipes still running carry on here
}

ManagerUI::~ManagerUI()
{
    // RetroFE is going: a game waiting to start goes too, unless it waits for this reload
    launches_.shutdown();
    afterReload_.shutdown();
    deInitialize();
    if (automationTarget().ui == this) {
        automationTarget().ui = nullptr;   // until the RetroFE that comes back from the reload makes its own
    }
    Setup::setConfiguration(nullptr);
}

bool ManagerUI::initialize(SDL_Window* window, SDL_Renderer* renderer, FontCache* fontCache)
{
    std::vector<std::pair<std::string, std::string>> displays;
    for (int index = 0; index < SDL_GetNumVideoDisplays(); ++index) {
        SDL_Rect bounds{};
        SDL_GetDisplayBounds(index, &bounds);
        displays.push_back(MousePolicy::displayOption(index, { bounds.x, bounds.y, bounds.w, bounds.h }));
    }
    model_.setDisplays(displays);
    if (context_) {
        return true;
    }
    if (!window || !renderer) {
        return false;
    }
    window_ = window;
    renderer_ = renderer;
    fontCache_ = fontCache;

    readToggleKey();

    IMGUI_CHECKVERSION();
    context_ = ImGui::CreateContext();
    ImGui::SetCurrentContext(context_);

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;

    // Size everything for the screen: 1.0 at 720p, larger on bigger displays
    int outputHeight = 0;
    SDL_GetRendererOutputSize(renderer_, nullptr, &outputHeight);
    scale_ = std::max(1.0f, static_cast<float>(outputHeight) / 720.0f);
    view_.setScale(scale_);
    view_.setRenderer(renderer_);

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.WindowPadding = ImVec2(18.0f, 16.0f);
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 8.0f);
    style.ScaleAllSizes(scale_);

    // The atlas only reads the font, so the embedded data can be shared
    ImFontConfig fontConfig;
    fontConfig.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(retrofe_builtin_font),
                                   static_cast<int>(retrofe_builtin_font_size),
                                   std::round(18.0f * scale_), &fontConfig);

    if (!ImGui_ImplSDL2_InitForSDLRenderer(window_, renderer_)) {
        LOG_ERROR("Manager", "Could not initialize the SDL backend");
        ImGui::DestroyContext(context_);
        context_ = nullptr;
        return false;
    }
    if (!ImGui_ImplSDLRenderer2_Init(renderer_)) {
        LOG_ERROR("Manager", "Could not initialize the renderer backend");
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext(context_);
        context_ = nullptr;
        return false;
    }

    // Forms are loaded when first opened, from the layout in use now
    forms_.clear();
    startLibrary();
    if (!providersAdded_) {
        Manager::Services services{ config_ };
        services.library = library_.get();
        services.editor = libraryEditor_.get();
        services.requestReload = [this] { reloadWhenClosed_ = true; };
        services.requestLaunch = [this](const std::string& collection, const std::string& game) {
            LaunchRequest request{ collection, game, gameTitle(collection, game) };
            request.returning.frames = nav_.frames();
            if (!request.returning.frames.empty() && widget_) {
                request.returning.frames.back().focus = widget_->focus();
            }
            request.returning.providers = model_.saveView();
            launches_.want(request);   // handleResult closes the manager for it
        };
        services.sameInputs = Manager::padSameInputs;
        if (FileDialog::isSupported()) {
            // Not now: the press that asked is still being handled; update() opens it
            services.pickWithSystem = [this](const Manager::Services::SystemPick& pick) { systemPick_ = pick; };
        }
        services.mousePresent = [this] { return mouseUse_.present(SDL_GetTicks()); };
        services.reloadControls = [this] {
            if (reloadControls_) {
                reloadControls_();
            }
            readToggleKey();
            navHeld_.fill(true);   // the Select that saved is still held
        };
        Manager::registerProviders(model_, services);
        model_.setPendingChanges([this] { return pendingChanges(); });
        providersAdded_ = true;
    }
    LOG_INFO("Manager", "Press " + std::string(SDL_GetScancodeName(toggleKey_)) + " to open Settings");
    return true;
}

void ManagerUI::readToggleKey()
{
    // controls.manager picks the key that opens Settings: the first keyboard key it lists
    toggleKey_ = SDL_SCANCODE_F10;
    std::string toggle;
    if (!config_.getProperty("controls.manager", toggle)) {
        return;
    }
    std::vector<std::string> keys;
    Utils::listToVector(toggle, keys, ',');
    for (const std::string& name : keys) {
        SDL_Scancode key = SDL_GetScancodeFromName(Utils::trimEnds(name).c_str());
        if (key != SDL_SCANCODE_UNKNOWN) {
            toggleKey_ = key;
            return;
        }
    }
    LOG_WARNING("Manager", "controls.manager lists no keyboard key, using " + std::string(SDL_GetScancodeName(toggleKey_)));
}

const Forms::Form* ManagerUI::form(const std::string& id)
{
    auto found = forms_.find(id);
    if (found == forms_.end()) {
        // A layout can provide its own versions in layouts/<layout>/forms/
        std::string layoutName;
        config_.getProperty(OPTION_LAYOUT, layoutName);
        found = forms_.emplace(id, Forms::load(id, layoutName)).first;
    }
    return found->second.get();
}

void ManagerUI::startLibrary()
{
    if (library_) {
        return;
    }
    // Paths as RetroFE resolved them, so command-line and settings overrides count
    Library::ScanOptions options;
    options.root = Configuration::absolutePath;
    options.firstCollection = Setup::firstCollection();
    config_.getPropertyAbsolutePath(OPTION_BASEITEMPATH, options.baseItemPath);
    config_.getPropertyAbsolutePath(OPTION_BASEMEDIAPATH, options.baseMediaPath);
    options.layoutsPath = Configuration::layoutsPath();
    library_ = std::make_unique<Library::Indexer>(options);
    libraryEditor_ = std::make_unique<Library::Editor>(Configuration::absolutePath);
}

void ManagerUI::deInitialize()
{
    if (!context_) {
        return;
    }
    if (open_) {
        close();
    }
    retireScreen();
    for (auto& screen : retired_) {
        screen->shutdown();
    }
    retired_.clear();
    destroyPage();
    view_.freeImages();
    view_.setRenderer(nullptr);
    ImGui::SetCurrentContext(context_);
    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext(context_);
    context_ = nullptr;
    window_ = nullptr;
    renderer_ = nullptr;
}

void ManagerUI::open(const std::string& form, const Forms::Params& params)
{
    browserOpening_.reset();
    if (!context_) {
        return;
    }
    if (!this->form(form)) {
        LOG_ERROR("Manager", "Can't open " + form + ": there's no such form");
        return;
    }
    nav_.open(form, params);
    show();
}

bool ManagerUI::push(const std::string& form, const Forms::Params& params)
{
    launchReturn_.reset();
    browserOpening_.reset();
    if (!context_) {
        return false;
    }
    // A form that doesn't exist (e.g. a typo in open="") is reported where the user is
    if (!this->form(form)) {
        LOG_ERROR("Manager", "Can't open " + form + ": there's no such form");
        setStatus("This screen isn't available (" + form + "). Check the log for details.", Forms::StatusKind::Error);
        return false;
    }
    Forms::Params opened = params;
    if (const Navigator::Frame* frame = nav_.current()) {
        // Kept for the crumbs of the screens over it, as it reads now (a rename changes it)
        const Forms::Form* shown = this->form(frame->form);
        nav_.setTitle(shown ? Forms::title(*shown, model_) : frame->form);
        auto pickFor = opened.find(pickForParam);
        if (pickFor != opened.end() && pickFor->second == paramOf(*frame, pickForParam)) {
            // Passed on from a picker (a link keeps its params): what it opens isn't one
            opened.erase(pickForParam);
            opened.erase(pickValueParam);
        }
        else if (pickFor != opened.end() && !pickFor->second.empty() && !opened.count(pickValueParam)) {
            // Read now, on the screen whose field it is
            opened[pickValueParam] = model_.get(pickFor->second);
        }
    }
    nav_.push(form, opened, widget_ ? widget_->focus() : view_.focus());
    show();
    return true;
}

void ManagerUI::back()
{
    launchReturn_.reset();
    browserOpening_.reset();
    if (nav_.back()) {
        show();
    }
    else {
        close();
    }
}

bool ManagerUI::mayLeave(bool everything, Manager::Leave how)
{
    // The current screen, or every screen when the manager is closing
    std::vector<Manager::Screen> leaving;
    const std::vector<Navigator::Frame>& frames = nav_.frames();
    for (auto frame = frames.rbegin(); frame != frames.rend(); ++frame) {
        leaving.push_back(Manager::Screen{ frame->form, frame->params });
        if (!everything) {
            break;
        }
    }
    // A screen with its own dialog for unsaved changes asks there
    if (screen_ && screen_->askToLeave()) {
        leave_.reset();
        return false;
    }
    std::string warning;
    for (const Manager::Screen& screen : leaving) {
        // leaving[0] is the current screen, the only one that can draw itself
        if (screen_ && &screen == &leaving.front()) {
            warning = screen_->leaving();
        }
        if (warning.empty()) {
            warning = model_.leaving(screen);
        }
        if (!warning.empty()) {
            break;
        }
    }
    switch (leave_.ask(how, warning)) {
    case Manager::LeaveWarning::Verdict::Leave:
        return true;
    case Manager::LeaveWarning::Verdict::LeaveDropping:
        // Warned about leaving this way already: leave, dropping the changes
        if (screen_) {
            screen_->discard();
        }
        for (const Manager::Screen& screen : leaving) {
            model_.discard(screen);
        }
        return true;
    case Manager::LeaveWarning::Verdict::Warn:
        break;
    }
    setStatus(leave_.message(), Forms::StatusKind::Error);
    return false;
}

bool ManagerUI::requestBack()
{
    if (!mayLeave(nav_.depth() <= 1, Manager::Leave::Back)) {
        return false;
    }
    back();
    return true;
}

void ManagerUI::backTo(size_t index)
{
    while (open_ && nav_.depth() > index + 1) {
        if (!requestBack()) {
            return;   // it says why; a second click leaves
        }
    }
}

bool ManagerUI::unsaved(bool everything)
{
    const std::vector<Navigator::Frame>& frames = nav_.frames();
    for (auto frame = frames.rbegin(); frame != frames.rend(); ++frame) {
        if (model_.unsaved(Manager::Screen{ frame->form, frame->params })) {
            return true;
        }
        if (!everything) {
            break;
        }
    }
    return false;
}

bool ManagerUI::picking() const
{
    const Navigator::Frame* frame = nav_.current();
    return frame && nav_.depth() > 1 && !paramOf(*frame, pickForParam).empty();
}

std::string ManagerUI::pickerMark(const Forms::Form* shown)
{
    return shown && !shown->marked.empty() ? model_.get(shown->marked) : "";
}

std::string ManagerUI::backLabel()
{
    const Navigator::Frame* frame = nav_.current();
    const Forms::Form* shown = frame ? form(frame->form) : nullptr;
    const bool closes = nav_.depth() <= 1;
    return Forms::backLabel(shown ? shown->back : "", picking() || unsaved(closes), closes);
}

std::vector<std::string> ManagerUI::crumbs()
{
    std::vector<std::string> titles;
    const std::vector<Navigator::Frame>& frames = nav_.frames();
    for (size_t i = 0; i + 1 < frames.size(); i++) {
        const Forms::Form* shown = frames[i].title.empty() ? form(frames[i].form) : nullptr;
        titles.push_back(!frames[i].title.empty() ? frames[i].title : shown && !shown->title.empty() ? shown->title : frames[i].form);
    }
    return titles;
}

bool ManagerUI::requestClose(Manager::Leave how)
{
    if (!mayLeave(true, how)) {
        return false;
    }
    close();
    return true;
}

bool ManagerUI::requestQuit()
{
    if (!requestClose(Manager::Leave::Quit)) {
        return false;
    }
    reloadRequested_ = false;
    afterReload_.clear();   // there's no reload to come back from
    return true;
}

Manager::PendingChanges ManagerUI::pendingChanges() const
{
    Manager::PendingChanges pending;
    if (library_) {
        pending.library = library_->pendingChanges();
        pending.libraryFlag = library_->changesPending();
    }
    pending.reloadAsked = reloadWhenClosed_ || reloadRequested_;
    pending.held = reloadHeld_;
    return pending;
}

bool ManagerUI::reopenAfterReload()
{
    Manager::AfterReload::Screen screen;
    if (!context_ || locked_ || !afterReload_.takeReopen(screen)) {
        return false;
    }
    // Searches, filters and a form's choices as they were (Provider::saveView):
    // after the refresh that opening Manage does, before the screens are shown
    model_.refresh();
    model_.restoreView(screen.providers);
    refreshed_ = true;
    restoredMessage_ = screen.message;
    restoredKind_ = screen.kind;
    if (!screen.frames.empty()) {
        // The same screens as before the reload, at once; those whose record
        // is gone are dropped once the library has been read again (update)
        auto frames = screen.frames;
        while (!frames.empty() && !nav_.restore(frames, [this](const Navigator::Frame& frame) { return form(frame.form) != nullptr; })) {
            frames.pop_back();
        }
        if (!frames.empty()) show();
        else open("manage");
        checkRestored_ = open_ && library_;
        // A row that's there only once the library is read (a game, a launcher)
        // isn't there yet: where the user was is applied again then
        if (checkRestored_ && nav_.current()) refocus_.arm(nav_.current()->focus);
    }
    else {
        open("manage");
        if (open_ && screen.form != "manage") push(screen.form, screen.params);
    }
    refreshed_ = false;
    if (open_) {
        setStatus(screen.message, screen.kind);
        LOG_NOTICE("Manager", Manager::AfterReload::reopenedLine(afterReload_.reopened()) + " on " + nav_.current()->form);
        if (!checkRestored_) finishRestore();
    }
    return open_;
}

void ManagerUI::finishRestore()
{
    LOG_NOTICE("Manager", Manager::AfterReload::restoredLine(afterReload_.reopened()));
}

void ManagerUI::show()
{
    launchNotice_.clear();
    browserOpening_.reset();
    const Navigator::Frame* frame = nav_.current();
    if (!frame) {
        close();
        return;
    }
    // The old screen goes first: a text field still being edited there is cancelled on its own screen
    destroyPage();
    view_.discardImages();
    retireScreen();

    if (pointerClickInProgress_ || (context_ && ImGui::GetCurrentContext() == context_ && ImGui::IsMouseReleased(0))) pointerClicks_.guard(SDL_GetTicks());
    bool wasOpen = open_;
    status_.clear();
    capture_.clear();   // a capture belongs to the screen that asked for it
    leave_.reset();
    launches_.screenChanged();
    view_.reset(frame->focus);
    focusNext_ = true;
    open_ = true;
    if (!wasOpen) {
        if (!refreshed_) model_.refresh();   // reopenAfterReload did, before restoring the view
        cursorWasShown_ = SDL_ShowCursor(SDL_QUERY);
        // Files may have changed since the last look (games added outside RetroFE)
        if (library_) {
            library_->rebuild();
        }
    }
    model_.setScreen(frame->form, frame->params);
    bool focusSystem = hubProgress_.focusSystem(frame->form == "manage", model_.get("info:hasLaunchers") == "yes");
    const Forms::Form* shown = form(frame->form);
    if (shown) {
        Forms::applyDefaults(*shown, model_);
    }
    nav_.setTitle(shown ? Forms::title(*shown, model_) : frame->form);
    if (picking()) {
        view_.setPicker(paramOf(*frame, pickForParam), paramOf(*frame, pickValueParam), pickerMark(shown));
    }

    // A screen that draws itself (the theme editor) does so whatever formsRenderer says
    if (showImGuiScreen(*frame)) {
        navHeld_.fill(true);
        return;
    }

    // Draw it as a layout page unless asked for ImGui, or the page can't be built
    std::string renderer;
    config_.getProperty("formsRenderer", renderer);
    if (Utils::toLower(renderer) == "imgui" || !buildPage()) {
        SDL_ShowCursor(SDL_ENABLE);
    }
    else {
        widget_->restoreFocus(frame->focus);
        if (focusSystem) widget_->focusOn("system-add");
    }

    // Controls held while opening (e.g. the Select that chose it) must be released first
    navHeld_.fill(true);
}

void ManagerUI::close()
{
    launchReturn_.reset();
    systemPick_.reset();
    browserOpening_.reset();
    mouseUse_.reset();
    pointerClicks_.reset();
    nav_.clear();
    hubProgress_.reset();
    leave_.reset();
    capture_.clear();
    if (!open_) {
        return;
    }
    open_ = false;
    destroyPage();
    view_.discardImages();
    retireScreen();
    SDL_ShowCursor(cursorWasShown_);

    bool reload = pendingChanges().needsReloadOnClose();
    // Changes that asked for a reload once the user was done, including library edits
    if (library_ && library_->changesPending()) {
        library_->clearPendingChanges();
    }
    if (reload) {
        reloadWhenClosed_ = false;
        reloadRequested_ = true;
        // A bare install that's now set up (e.g. its first system added in
        // Systems) keeps its built-in defaults in a settings.conf; without
        // one, RetroFE would open Manage at every start
        std::string error;
        if (!model_.ensureSettingsFile(error)) {
            LOG_ERROR("Manager", error);
        }
    }
}

bool ManagerUI::showImGuiScreen(const Navigator::Frame& frame)
{
    if (frame.form != Themes::editorForm && frame.form != Themes::layoutEditorForm) {
        return false;
    }
    ThemeEditorScreen::Context context;
    context.config = &config_;
    context.window = window_;
    context.renderer = renderer_;
    context.fontCache = fontCache_;
    context.scale = scale_;
    context.root = Configuration::absolutePath;
    context.layouts = Configuration::layoutsPath();
    context.loadCollection = loadCollection_;
    context.currentCollection = currentCollection_;
    context.requestReload = [this] { reloadWhenClosed_ = true; };
    context.library = library_.get();
    screen_ = Themes::makeEditorScreen(frame.form, context, frame.params);
    SDL_ShowCursor(SDL_ENABLE);
    return true;
}

void ManagerUI::retireScreen()
{
    // Not deleted here: this can run inside the render pass (a button's
    // result), and a screen frees textures and pages. update() does it.
    if (screen_) {
        screen_->retire();
        retired_.push_back(std::move(screen_));
    }
}

bool ManagerUI::buildPage()
{
    const Navigator::Frame* frame = nav_.current();
    const Forms::Form* shown = frame ? form(frame->form) : nullptr;
    if (!shown || !fontCache_) {
        return false;
    }

    // The layout styles a screen with forms/<id>/<page>.xml, or all of them with
    // forms/<page>.xml, for the page collections are drawn with (LayoutPages::formFile)
    std::string layoutName;
    config_.getProperty(OPTION_LAYOUT, layoutName);
    std::string formsPath = Utils::combinePath(Configuration::layoutsPath(), layoutName, "forms");
    std::string file = layoutName.empty() ? "" : LayoutPages::formFile(formsPath, frame->form, layoutPage_);

    PageBuilder builder(layoutName, "layout", config_, fontCache_);
    if (!file.empty()) {
        builder.setLayoutFile(file);
    }
    else {
        builder.setLayoutXml(Builtin::layoutXml("form"), formsPath);
    }

    Page* page = builder.buildPage();
    if (!page || builder.formWidgets().empty()) {
        LOG_ERROR("Manager", "The " + frame->form + " page has no <form>, using ImGui instead");
        if (page) {
            page->deInitialize();
            delete page;
        }
        return false;
    }

    widget_ = builder.formWidgets().front();
    widget_->bind(shown, &model_);
    std::string letterUp, letterDown;
    config_.getProperty("controls.letterUp", letterUp);
    config_.getProperty("controls.letterDown", letterDown);
    widget_->setLetterControls(!letterUp.empty() && !letterDown.empty());
    widget_->setCanBrowse(true);   // the file browser, on every platform
    widget_->setBackCloses(nav_.depth() <= 1);
    widget_->setBackLabel([this] { return backLabel(); });
    widget_->setCrumbs(crumbs());
    if (picking()) {
        widget_->setPicker(paramOf(*frame, pickForParam), paramOf(*frame, pickValueParam), pickerMark(shown));
    }
    page_ = page;
    page_->allocateGraphicsMemory();
    page_->start();
    return true;
}

void ManagerUI::syncKeyboard()
{
    bool editing = widget_ && widget_->isEditing();
    if (editing && !wasEditing_) {
        typedOnKeyboard_ = false;   // a new edit
    }
    wasEditing_ = editing;

    if (!editing) {
        closeKeyboard();
        return;
    }
    std::string enabled = "yes";
    config_.getProperty("onScreenKeyboard", enabled);
    if (!keyboardPage_ && !typedOnKeyboard_ && Forms::isTruthy(enabled)) {
        openKeyboard();
    }
}

void ManagerUI::handleKeyboardResult(KeyboardWidget::Result result)
{
    if (result == KeyboardWidget::Result::LineUp || result == KeyboardWidget::Result::LineDown) {
        widget_->moveEditLine(result == KeyboardWidget::Result::LineUp ? -1 : 1);
    }
    else if (result != KeyboardWidget::Result::None) {
        widget_->finishEditing(result == KeyboardWidget::Result::Done);
        syncKeyboard();
    }
    else {
        widget_->sendLiveText();
    }
}

bool ManagerUI::openKeyboard()
{
    std::string layoutName;
    config_.getProperty(OPTION_LAYOUT, layoutName);
    std::string formsPath = Utils::combinePath(Configuration::layoutsPath(), layoutName, "forms");
    std::string file = layoutName.empty() ? "" : LayoutPages::keyboardFile(formsPath, layoutPage_);

    PageBuilder builder(layoutName, "layout", config_, fontCache_);
    if (!file.empty()) {
        builder.setLayoutFile(file);
    }
    else {
        builder.setLayoutXml(Builtin::layoutXml("keyboard"), formsPath);
    }

    Page* page = builder.buildPage();
    if (!page || builder.keyboardWidgets().empty()) {
        LOG_ERROR("Manager", "The keyboard page has no <keyboard>");
        if (page) {
            page->deInitialize();
            delete page;
        }
        typedOnKeyboard_ = true;   // don't try again for this edit
        return false;
    }

    const Forms::Field* field = widget_->editingField();
    keyboard_ = builder.keyboardWidgets().front();
    std::string letterUp, letterDown;
    config_.getProperty("controls.letterUp", letterUp);
    config_.getProperty("controls.letterDown", letterDown);
    keyboard_->setLetterControls(!letterUp.empty() && !letterDown.empty());
    keyboard_->attach(&widget_->editText(), field ? field->label : "", field && field->type == Forms::FieldType::Number,
                      field && field->multiline);
    keyboardPage_ = page;
    keyboardPage_->allocateGraphicsMemory();
    keyboardPage_->start();

    // Controls still held from starting the edit must be released first
    navHeld_.fill(true);
    return true;
}

void ManagerUI::closeKeyboard()
{
    if (!keyboardPage_) {
        return;
    }
    keyboard_->detach();
    keyboardPage_->stop();
    keyboardPage_->deInitialize();
    delete keyboardPage_;
    keyboardPage_ = nullptr;
    keyboard_ = nullptr;
}

void ManagerUI::destroyPage()
{
    closeKeyboard();
    wasEditing_ = false;
    if (!page_) {
        return;
    }
    page_->stop();
    page_->deInitialize();
    delete page_;
    page_ = nullptr;
    widget_ = nullptr;
}

bool ManagerUI::captureEvent(const SDL_Event& e)
{
    if (!Manager::CaptureEvents::isInput(e)) {
        return false;
    }
    Manager::CaptureEvents::Event event = captureEvents_.read(e);
    float now = static_cast<float>(SDL_GetTicks()) / 1000.0f;
    if (event.type == Manager::CaptureEvents::Event::Type::Down) {
        capture_.press(event.input, now);
    }
    else if (event.type == Manager::CaptureEvents::Event::Type::Up) {
        capture_.release(event.input, now);
    }
    // Nothing reaches the screen meanwhile (navigate() waits too), but
    // RetroFE's input still follows keys and buttons going up and down, so
    // a control held when the capture started doesn't stay pressed
    return e.type == SDL_TEXTINPUT || e.type == SDL_TEXTEDITING || e.type == SDL_MOUSEBUTTONDOWN
        || e.type == SDL_MOUSEBUTTONUP || e.type == SDL_MOUSEWHEEL;
}

void ManagerUI::updateCapture()
{
    if (capture_.state() == Manager::InputCapture::State::Idle) {
        return;
    }
    float now = static_cast<float>(SDL_GetTicks()) / 1000.0f;
    capture_.update(now);
    switch (capture_.state()) {
    case Manager::InputCapture::State::Waiting: {
        std::string prompt = capture_.prompt(now);
        if (prompt != capturePrompt_) {
            capturePrompt_ = prompt;
            setStatus(prompt, Forms::StatusKind::Info);
        }
        break;
    }
    case Manager::InputCapture::State::Captured: {
        std::string token = capture_.token();
        std::string bind = captureBind_;
        std::string action = captureAction_;
        endCapture();
        LOG_INFO("Manager", "Captured input " + token);
        model_.set(bind, token);
        bool changed = false;
        if (!action.empty()) {
            auto result = model_.runAction(action);
            changed = result.ok && !result.info;
            handleResult(result);
        }
        if (widget_) {
            if (changed) widget_->markEdited();
            widget_->invalidate();
        }
        break;
    }
    case Manager::InputCapture::State::Cancelled:
    case Manager::InputCapture::State::TimedOut: {
        std::string message = capture_.endMessage();
        endCapture();
        setStatus(message, Forms::StatusKind::Info);   // cancelled or timed out: nothing was added
        break;
    }
    case Manager::InputCapture::State::Idle:
        break;
    }
}

void ManagerUI::endCapture()
{
    capture_.clear();
    capturePrompt_.clear();
    // What was pressed for the capture mustn't also act on the screen
    navHeld_.fill(true);
}

void ManagerUI::notePress()
{
    lastInput_ = SDL_GetTicks();
    // The user is somewhere now: the focus restored after a reload stays as they left it
    refocus_.pressed();
    // An error holds the automatic reload until the next press (or another screen) clears it
    if (statusKind_ == Forms::StatusKind::Error && !status_.empty()) {
        setStatus("", Forms::StatusKind::Success);
    }
}

void ManagerUI::noteInput(const SDL_Event& e)
{
    // Every input counts for the quiet period before an automatic reload: keys,
    // typing (the on-screen keyboard's clicks included), pads, the mouse, touch.
    // Not a stick at rest, nor the pointer moving because RetroFE moved it.
    const int deadZone = 16000;
    switch (e.type) {
    case SDL_KEYDOWN:
    case SDL_TEXTINPUT:
    case SDL_TEXTEDITING:
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEWHEEL:
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_JOYBUTTONDOWN:
    case SDL_FINGERDOWN:
        notePress();
        break;
    case SDL_JOYHATMOTION:
        if (e.jhat.value != SDL_HAT_CENTERED) notePress();
        else lastInput_ = SDL_GetTicks();
        break;
    case SDL_CONTROLLERAXISMOTION:
        if (std::abs(static_cast<int>(e.caxis.value)) > deadZone) notePress();
        break;
    case SDL_JOYAXISMOTION:
        if (std::abs(static_cast<int>(e.jaxis.value)) > deadZone) notePress();
        break;
    case SDL_MOUSEMOTION:
        if ((e.motion.xrel || e.motion.yrel)
            && (!SDL::hasWarped() || SDL_GetTicks() - SDL::lastWarp() >= Browser::MouseUse::warpQuietMs)) {
            lastInput_ = SDL_GetTicks();
        }
        break;
    case SDL_KEYUP:
    case SDL_MOUSEBUTTONUP:
    case SDL_CONTROLLERBUTTONUP:
    case SDL_JOYBUTTONUP:
    case SDL_FINGERUP:
    case SDL_FINGERMOTION:
        lastInput_ = SDL_GetTicks();
        break;
    default:
        break;
    }
}

bool ManagerUI::handleEvent(const SDL_Event& e)
{
    // Recipes are running: they have the screens to themselves
    if (open_ && context_ && automating()) {
        return automationInput(e);
    }
    if (open_) {
        noteInput(e);
    }
    // Back from a game, the screens it was started from come back once the
    // library is read again, unless the user does something first
    if (launchReturn_) {
        bool cancel = false;
        if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
            cancel = launchReturnWait_.input(0, e.key.keysym.scancode, e.type == SDL_KEYDOWN, e.key.repeat != 0);
        }
        else if (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) {
            int64_t id = static_cast<int64_t>(e.cbutton.which) * 256 + e.cbutton.button;
            cancel = launchReturnWait_.input(1, id, e.type == SDL_CONTROLLERBUTTONDOWN);
        }
        else if (e.type == SDL_JOYBUTTONDOWN || e.type == SDL_JOYBUTTONUP) {
            int64_t id = static_cast<int64_t>(e.jbutton.which) * 256 + e.jbutton.button;
            cancel = launchReturnWait_.input(2, id, e.type == SDL_JOYBUTTONDOWN);
        }
        else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL) {
            cancel = true;
        }
        if (cancel) {
            cancelLaunchReturn();
        }
        else if (e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT || e.type == SDL_CONTROLLERBUTTONDOWN
                 || e.type == SDL_JOYBUTTONDOWN) {
            return true;   // a held input mustn't leave the waiting screen either
        }
    }
    if (!context_) {
        return false;
    }
    if (open_) {
        if (SDL::hasWarped()) mouseUse_.warped(SDL::lastWarp());
        if (e.type == SDL_MOUSEMOTION) {
            mouseUse_.motion(SDL_GetTicks(), e.motion.xrel, e.motion.yrel, e.motion.which == SDL_TOUCH_MOUSEID);
        }
        if (e.type == SDL_MOUSEBUTTONDOWN) mouseUse_.press(SDL_GetTicks(), e.button.which == SDL_TOUCH_MOUSEID);
    }
    const bool mouseDown = e.type == SDL_MOUSEBUTTONDOWN;
    const bool mappedMouse = mouseDown && input_.mouseButtonMapped(e.button.button);
    // Double clicks and quick second clicks after a click that changed something are dropped:
    // pointer clicks on layout pages and in the ImGui form fallback, and every press during a
    // capture. Mapped buttons on layout pages are controls (never dropped), and an ImGui screen
    // such as the theme editor owns its mouse, double clicks included.
    // On the on-screen keyboard a quick second click is a second key press ("ll"); clicks
    // outside it are checked where they are handled.
    const bool pointerFiltered = capture_.active() || (page_ ? !mappedMouse && !keyboardPage_ : !screen_);
    if (open_ && mouseDown && pointerFiltered && !pointerClicks_.accepts(e.button.clicks, SDL_GetTicks())) return true;
    if (open_ && page_) {
        bool hide = false;
        config_.getProperty("hideMouse", hide);
        if (e.type == SDL_KEYDOWN || e.type == SDL_CONTROLLERBUTTONDOWN || (e.type == SDL_CONTROLLERAXISMOTION && std::abs(static_cast<int>(e.caxis.value)) > 16000) || e.type == SDL_JOYBUTTONDOWN || (e.type == SDL_JOYHATMOTION && e.jhat.value != SDL_HAT_CENTERED) || (e.type == SDL_JOYAXISMOTION && std::abs(static_cast<int>(e.jaxis.value)) > 16000)) {
            if (hide) SDL_ShowCursor(SDL_DISABLE);
        }
        if (e.type == SDL_MOUSEMOTION && e.motion.which != SDL_TOUCH_MOUSEID && (e.motion.xrel || e.motion.yrel)) {
            if (!SDL::hasWarped() || SDL_GetTicks() - SDL::lastWarp() >= Browser::MouseUse::warpQuietMs) SDL_ShowCursor(SDL_ENABLE);
        }
        if (mouseDown && e.button.which != SDL_TOUCH_MOUSEID) {
            bool hidden = SDL_ShowCursor(SDL_QUERY) == SDL_DISABLE;
            SDL_ShowCursor(SDL_ENABLE);
            if (hidden && !mappedMouse && e.button.button == SDL_BUTTON_LEFT) { leave_.reset(); return true; }
        }
    }
    if (open_ && (e.type == SDL_MOUSEWHEEL || (screen_ && mouseDown && e.button.button == SDL_BUTTON_LEFT && !mappedMouse))) leave_.reset();
    // Press it now takes every input first, the Settings key and Escape included
    if (open_ && capture_.active()) {
        bool handled = captureEvent(e);
        return e.type == SDL_MOUSEBUTTONUP ? false : handled;
    }
    // Kiosk mode keeps people out of Settings, where they could turn it off
    if (e.type == SDL_KEYDOWN && e.key.keysym.scancode == toggleKey_ && !locked_) {
        // Opens Settings, or closes it; from another screen it switches to
        // Settings. Either way the screens open now are left.
        if (!e.key.repeat && mayLeave(true, Manager::Leave::Close)) {
            nav_.toggle(settingsForm) ? show() : close();
        }
        return true;
    }
    if (!open_) {
        return false;
    }

    if (page_) {
        // Typing on a real keyboard puts the on-screen one away for this edit, so keys
        // that are also mapped controls (e.g. back = B) just type
        if (keyboardPage_) {
            SDL_Keycode key = e.type == SDL_KEYDOWN ? e.key.keysym.sym : 0;
            bool ctrl = e.type == SDL_KEYDOWN && (e.key.keysym.mod & KMOD_CTRL);
            bool printable = key >= 32 && key < 127 && !(e.key.keysym.mod & (KMOD_CTRL | KMOD_ALT | KMOD_GUI));
            if (printable || e.type == SDL_TEXTINPUT) {
                typedOnKeyboard_ = true;
                closeKeyboard();
            }
            // On the on-screen keyboard Enter is Select, which presses the focused key
            // (Ctrl+Enter still keeps a multi-line text), and the arrows move between
            // keys; Home, End and Page Up/Down still move in a multi-line text
            else if (((key == SDLK_RETURN || key == SDLK_KP_ENTER) && !ctrl)
                     || key == SDLK_UP || key == SDLK_DOWN || key == SDLK_LEFT || key == SDLK_RIGHT) {
                return false;
            }
        }
        // Mapped buttons remain RetroFE controls.
        if (e.type == SDL_MOUSEBUTTONDOWN) {
            if (mappedMouse) return false;
            SDL_Window* window = SDL::getWindow(keyboard_ ? keyboard_->monitor() : widget_->monitor());
            if (keyboardPage_ && window && e.button.windowID == SDL_GetWindowID(window)) {
                if (e.button.button == SDL_BUTTON_X1) {
                    widget_->navigate(FormWidget::Nav::Back);
                    syncKeyboard();
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    int width, height;
                    SDL_GetWindowSize(window, &width, &height);
                    auto point = keyboard_->windowToLayout(static_cast<float>(e.button.x), static_cast<float>(e.button.y), width, height);
                    if (keyboard_->contains(point.first, point.second)) {
                        leave_.reset();
                        if (keyboard_->click(point.first, point.second)) handleKeyboardResult(keyboard_->clickResult());
                    } else {
                        if (!pointerClicks_.accepts(e.button.clicks, SDL_GetTicks())) return true;
                        auto formPoint = widget_->windowToLayout(static_cast<float>(e.button.x), static_cast<float>(e.button.y), width, height);
                        if (!widget_->clickIsBack(formPoint.first, formPoint.second)) leave_.reset();
                        bool armed = widget_->confirmationArmed();
                        const Forms::Field* editedField = widget_->editingField();
                        pointerClickInProgress_ = true;
                        if (!widget_->click(formPoint.first, formPoint.second)) requestBack();
                        if (widget_) handleWidgetResults();
                        if (widget_ && widget_->isEditing() && widget_->editingField() != editedField) {
                            closeKeyboard();
                            wasEditing_ = false;
                        }
                        syncKeyboard();
                        pointerClickInProgress_ = false;
                        if (widget_ && !armed && widget_->confirmationArmed()) pointerClicks_.guard(SDL_GetTicks());
                    }
                }
            } else if (!keyboardPage_ && window && e.button.windowID == SDL_GetWindowID(window)) {
                if (e.button.button == SDL_BUTTON_X1) {
                    if (!widget_->navigate(FormWidget::Nav::Back)) requestBack();
                } else if (e.button.button == SDL_BUTTON_LEFT) {
                    int width, height;
                    SDL_GetWindowSize(window, &width, &height);
                    auto point = widget_->windowToLayout(static_cast<float>(e.button.x), static_cast<float>(e.button.y), width, height);
                    if (!widget_->clickIsBack(point.first, point.second)) leave_.reset();
                    bool armed = widget_->confirmationArmed();
                    pointerClickInProgress_ = true;
                    if (!widget_->click(point.first, point.second)) requestBack();
                    if (widget_) handleWidgetResults();
                    syncKeyboard();
                    pointerClickInProgress_ = false;
                    if (widget_ && !armed && widget_->confirmationArmed()) pointerClicks_.guard(SDL_GetTicks());
                }
            }
            return true;
        }
        if (e.type == SDL_MOUSEWHEEL) {
            SDL_Window* window = SDL::getWindow(widget_->monitor());
            if (!keyboardPage_ && window && e.wheel.windowID == SDL_GetWindowID(window)) {
                widget_->wheel(e.wheel.y);
            }
            return true;
        }
        // Typing goes to the field being edited; everything else is left for RetroFE's controls
        if (widget_->handleTextEvent(e)) {
            return true;
        }
        // Escape always goes back, whatever the controls say
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE && !e.key.repeat) {
            // Escape is usually the Back control too: this press is dealt with here, not again in navigate()
            navHeld_[5] = true;
            if (!widget_->navigate(FormWidget::Nav::Back)) {
                requestBack();
            }
            return true;
        }
        return false;
    }

    ImGui::SetCurrentContext(context_);

    // The mouse is ImGui's here (mapped buttons included, as before); an unmapped X1 goes back
    if (mouseDown && e.button.button == SDL_BUTTON_X1 && !mappedMouse) {
        if (!(screen_ && screen_->escape()) && !view_.cancelConfirm()) requestBack();
        return true;
    }
    // Escape goes back, unless it's being used to leave a text field
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE && !e.key.repeat && !ImGui::GetIO().WantTextInput) {
        // Escape is usually the Back control too: this press is dealt with here, not again in navigate()
        navHeld_[static_cast<size_t>(Manager::ImGuiScreen::Control::Back)] = true;
        if (screen_ && screen_->escape()) {
            return true;   // it closed a dialog or cancelled a drag
        }
        if (!view_.cancelConfirm()) {
            requestBack();
        }
        return true;
    }
    ImGui_ImplSDL2_ProcessEvent(&e);
    // A screen driven by RetroFE's controls: RetroFE's input sees the event
    // too (joysticks are read from their events), and navigate() follows.
    // Not a mouse click: the mouse is ImGui's there, and a control mapped to
    // a mouse button would turn every click into a press. (Releases still
    // go through, so a button held when the screen opened doesn't stick.)
    if (e.type == SDL_MOUSEBUTTONUP) return false;
    return e.type == SDL_MOUSEBUTTONDOWN || !(screen_ && screen_->wantsControls());
}

void ManagerUI::navigate(const Controls& held, float now)
{
    using Control = Manager::ImGuiScreen::Control;
    if (automating()) {
        // Recipes are running: Back asks to stop them, anything else carries on
        for (size_t i = 0; i < held.size(); i++) {
            if (held[i] && !navHeld_[i] && automating()) {
                if (i == static_cast<size_t>(Control::Back)) automationBack();
                else askingToStop_ = false;
            }
        }
        navHeld_ = held;
        return;
    }
    // A control held down (a pad's direction scrolling a list) is input too, though it sends no new events
    if (std::any_of(held.begin(), held.end(), [](bool down) { return down; })) {
        lastInput_ = SDL_GetTicks();
    }
    // A press before the screens a game was started from come back keeps the
    // user where they are (controls held since Manage opened don't count)
    for (size_t i = 0; launchReturn_ && i < held.size(); i++) {
        if (launchReturnWait_.input(3, static_cast<int64_t>(i), held[i])) {
            cancelLaunchReturn();
        }
    }
    if (launchReturn_) {
        navHeld_ = held;
        return;
    }
    // Controls' order; page up/down jump to a form's pinned action bar and back
    static constexpr FormWidget::Nav navs[] = {
        FormWidget::Nav::Up, FormWidget::Nav::Down, FormWidget::Nav::Left,
        FormWidget::Nav::Right, FormWidget::Nav::Select, FormWidget::Nav::Back,
        FormWidget::Nav::PageUp, FormWidget::Nav::PageDown, FormWidget::Nav::LetterUp, FormWidget::Nav::LetterDown
    };
    static_assert(sizeof(navs) / sizeof(navs[0]) == std::tuple_size<Controls>::value, "a Nav per control");
    const float repeatDelay = 0.4f;
    const float repeatInterval = 0.09f;

    // Waiting for "press it now": the press is the capture's, not the screen's
    if (capture_.active()) {
        return;
    }

    // Whether control i acts now: once when pressed, and while held for the
    // ones that repeat (everything but select and back)
    auto acts = [&](size_t i, bool& repeat) {
        bool repeats = i != static_cast<size_t>(Control::Select) && i != static_cast<size_t>(Control::Back);
        // On a form, page up/down jump into the bar and back: once a press
        if (page_ && (i == static_cast<size_t>(Control::PageUp) || i == static_cast<size_t>(Control::PageDown))) {
            repeats = false;
        }
        bool act = false;
        repeat = false;
        if (held[i] && !navHeld_[i]) {
            act = true;
            navRepeatAt_[i] = now + repeatDelay;
        }
        else if (held[i] && navHeld_[i] && repeats && now >= navRepeatAt_[i]) {
            act = true;
            repeat = true;
            navRepeatAt_[i] = now + repeatInterval;
        }
        navHeld_[i] = held[i];
        return act;
    };

    // An ImGui screen that asked for RetroFE's controls gets every press
    if (screen_ && !page_) {
        if (!screen_->wantsControls()) {
            return;
        }
        screen_->controlsHeld(held);
        for (size_t i = 0; i < held.size() && screen_; i++) {
            bool repeat = false;
            if (acts(i, repeat)) {
                // As on a layout-drawn screen: anything but Back after a warning starts over
                if (static_cast<Control>(i) != Control::Back) {
                    leave_.reset();
                }
                screen_->control(static_cast<Control>(i), repeat);
            }
        }
        return;
    }

    syncKeyboard();
    for (size_t i = 0; i < held.size() && widget_; i++) {
        FormWidget::Nav nav = navs[i];
        bool repeat = false;
        if (!acts(i, repeat)) {
            continue;
        }
        // While a field is edited the controls type on the on-screen keyboard
        // (page up/down mean nothing there)
        if (keyboard_ && (navs[i] == FormWidget::Nav::PageUp || navs[i] == FormWidget::Nav::PageDown)) {
            continue;
        }
        if (keyboard_) {
            handleKeyboardResult(keyboard_->navigate(nav));
            continue;
        }
        // Back after a warning about leaving leaves (the back button's Select
        // is Back); anything else and it warns again
        if (nav != FormWidget::Nav::Back && !(nav == FormWidget::Nav::Select && widget_->backFocused())) {
            leave_.reset();
        }
        if (!widget_->navigate(nav)) {
            requestBack();
        }
        else {
            syncKeyboard();   // a Select may have started editing
        }
    }
}

void ManagerUI::update(float dt)
{
    launchNotice_.update(dt);
    // Screens left since the last frame free their pages and textures here, outside the render pass
    for (auto& screen : retired_) {
        screen->shutdown();
    }
    retired_.clear();
    if (!open_) {
        return;
    }
    if (open_ && nav_.current() && hubProgress_.focusSystem(nav_.current()->form == "manage", model_.get("info:hasLaunchers") == "yes")) {
        if (widget_) widget_->focusOn("system-add");
    }
    if (launchReturn_ && Manager::LaunchReturnWait::ready(library_ && library_->index(),
        library_ && library_->status().state == Library::Indexer::State::Building)) {
        auto returning = std::move(*launchReturn_);
        launchReturn_.reset();
        finishLaunchReturn(returning.first, returning.second);
    }
    if (browserOpening_) {
        auto opening = browserOpening_;
        std::lock_guard<std::mutex> lock(opening->mutex);
        if (opening->ready) {
            if (const Forms::Form* browser = form(Browser::formId)) {
                nav_.push(Browser::formId, opening->places, widget_ ? widget_->focus() : view_.focus());
                if (!opening->folder.empty()) {
                    // The places list is never shown before the folder goes over it:
                    // its crumb gets the title it would have ("Choose a folder")
                    nav_.setTitle(model_.titleOf(*browser, Manager::Screen{ Browser::formId, opening->places }));
                    nav_.push(Browser::formId, opening->folder, {});
                }
                show();
            }
            browserOpening_.reset();
        }
    }
    updateCapture();
    if (systemPick_) {
        // The file browser's "Browse with Windows...": it blocks until closed
        Manager::Services::SystemPick pick = std::move(*systemPick_);
        systemPick_.reset();
        std::string path = pick.path;
        bool chosen = pick.folder ? FileDialog::pickFolder(window_, pick.title, path)
                                  : FileDialog::pickFile(window_, pick.title, pick.filterName, pick.pattern, path);
        navHeld_.fill(true);   // whatever was pressed meanwhile was the dialog's
        if (chosen && pick.chosen && open_) {
            handleResult(pick.chosen(path));
        }
    }
    model_.update(dt);
    if (screen_) {
        screen_->update(dt);
        if (screen_->takeBack()) {
            requestBack();
        }
    }
    else if (page_) {
        page_->update(dt);
        if (keyboardPage_) {
            keyboardPage_->update(dt);
        }
        handleWidgetResults();
        if (widget_) {
            syncKeyboard();
        }
    }
    else {
        view_.update(window_, model_);
    }
    // The recipes of retrofe --automate: a step at a time, Manage running meanwhile
    updateAutomation();
    if (!open_) {
        return;   // a step's action closed Manage (a reload it asked for), or --automate-quit
    }
    if (checkRestored_ && Manager::LaunchReturnWait::ready(library_ && library_->index(),
        library_ && library_->status().state == Library::Indexer::State::Building)) {
        checkRestored_ = false;
        const bool dropped = dropMissingRecords();
        if (auto focus = refocus_.take(!dropped)) {
            // The same screen as restored, and the user hasn't pressed anything
            // since: its rows are all there now, the focused one included
            if (widget_) {
                widget_->restoreFocus(*focus);
            }
            else if (!screen_) {
                view_.reset(*focus);
                const Navigator::Frame* frame = nav_.current();
                if (frame && picking()) {
                    view_.setPicker(paramOf(*frame, pickForParam), paramOf(*frame, pickValueParam), pickerMark(form(frame->form)));
                }
            }
        }
        refreshTitles();
        finishRestore();
    }
    // Saved changes are applied (RetroFE reloads, and Manage comes back here)
    // once nothing would be lost or cut short by it, and the user has paused
    Manager::ReloadHold hold;
    hold.pending = open_ && nav_.current() && pendingChanges().needsReloadOnClose();
    hold.unsaved = unsaved(true) || (screen_ && !screen_->leaving().empty()) || (widget_ && widget_->isEditing())
                || (!widget_ && !screen_ && view_.isEditing());
    hold.busy = model_.backgroundWork() || (screen_ && screen_->backgroundWork()) || browserOpening_ || systemPick_
             || launchReturn_ || capture_.state() != Manager::InputCapture::State::Idle
             || (library_ && library_->status().state == Library::Indexer::State::Building);
    hold.imguiScreen = screen_ != nullptr;
    hold.problem = statusKind_ == Forms::StatusKind::Error && !status_.empty();
    hold.automation = automating();
    hold.interacting = widget_ ? widget_->dropdownOpen() || widget_->confirmationArmed()
                               : !screen_ && (view_.dropdownOpen() || view_.confirmationArmed());
    hold.sinceInputMs = SDL_GetTicks() - lastInput_;
    if (hold.held() != reloadHeld_) {
        reloadHeld_ = hold.held();
        if (widget_) widget_->invalidate();   // the title's "2 changes waiting" comes or goes
    }
    if (hold.mayReloadNow()) {
        auto frames = nav_.frames();
        frames.back().focus = widget_ ? widget_->focus() : view_.focus();
        const auto& current = frames.back();
        // What the save said ("Created the launcher NES.") says it best once it
        // has taken effect, as the note or success it was; else what the screen
        // finished ("Copied 12 games..."); else how many changes were applied
        std::string message = status_;
        Forms::StatusKind kind = statusKind_;
        if (message.empty()) {
            message = model_.doneMessage(Manager::Screen{ current.form, current.params });
            kind = Forms::StatusKind::Success;
        }
        if (message.empty()) message = Manager::PendingChanges::appliedText(pendingChanges().count());
        afterReload_.reopen({ current.form, current.params, message, frames, model_.saveView(), kind });
        close();
    }
}

void ManagerUI::refreshTitles()
{
    // The titles kept for the crumbs were read before the save took effect:
    // a bound one (a launcher's, a game's) reads again, as that screen's
    const std::vector<Navigator::Frame>& frames = nav_.frames();
    for (size_t i = 0; i + 1 < frames.size(); i++) {
        const Forms::Form* shown = form(frames[i].form);
        std::string title = shown ? model_.boundTitle(*shown, Manager::Screen{ frames[i].form, frames[i].params }) : "";
        if (!title.empty()) nav_.setTitle(i, title);
    }
    if (widget_) widget_->setCrumbs(crumbs());
}

bool ManagerUI::dropMissingRecords()
{
    // A screen about a launcher, game or system that the saved change removed
    // (or renamed away) goes, with those opened from it
    auto index = library_ ? library_->index() : nullptr;
    if (!index || !open_) {
        return false;
    }
    auto exists = [&index](const Navigator::Frame& frame) {
        if (frame.form == "emulator" || frame.form.compare(0, 9, "emulator-") == 0) {
            Library::LauncherScope scope;
            const std::string id = paramOf(frame, "id");
            return id.empty() || frame.form == "emulator-new"
                || (Emulators::parseScope(paramOf(frame, "scope"), scope) && index->findLauncher(scope, id) >= 0);
        }
        if (frame.form == "game" || frame.form.compare(0, 5, "game-") == 0) {
            const std::string collection = paramOf(frame, "collection");
            const std::string id = paramOf(frame, "id");
            return id.empty() || index->findGame(collection, id) >= 0 || index->findHiddenGame(collection, id) >= 0;
        }
        if (frame.form == "system" || frame.form == "video" || frame.form.compare(0, 7, "system-") == 0
            || frame.form.compare(0, 6, "video-") == 0) {
            const std::string id = paramOf(frame, "id");
            return id.empty() || index->findCollection(id) >= 0;
        }
        return true;
    };
    std::vector<Navigator::Frame> frames = nav_.frames();
    auto missing = std::find_if(frames.begin(), frames.end(), [&](const Navigator::Frame& frame) { return !exists(frame); });
    if (missing == frames.end()) {
        return false;
    }
    frames.erase(missing, frames.end());
    if (frames.empty()) {
        open("manage");
    }
    else {
        nav_.restore(frames, [](const Navigator::Frame&) { return true; });
        show();
    }
    if (open_) {
        setStatus(restoredMessage_, restoredKind_);
    }
    return true;
}

void ManagerUI::handleWidgetResults()
{
    if (auto crumb = widget_->takeCrumb()) {
        backTo(*crumb);
        return;   // any other result belonged to the screen left
    }
    if (auto browse = widget_->takeBrowse()) {
        openBrowser(*browse);
    }
    if (widget_) {
        if (auto result = widget_->takeResult()) {
            handleResult(*result);
        }
    }
}

void ManagerUI::openBrowser(const FormWidget::Browse& browse)
{
    if (browserOpening_) return;
    // Never the system's dialog from a press: the browser is a screen like the others
    Browser::Request request;
    request.bind = browse.bind;
    if (browse.picks && picking()) {
        // The file chosen is what this picker picks (applyPick then applies it)
        request.bind = paramOf(*nav_.current(), pickForParam);
    }
    request.folder = browse.folder;
    request.label = browse.title;
    request.filterName = browse.filterName;
    request.pattern = browse.pattern;
    request.value = model_.get(browse.bind);
    request.start = browse.start.empty() ? "" : model_.get(browse.start);
    request.matching = browse.matching.empty() ? "" : model_.get(browse.matching);
    auto opening = std::make_shared<BrowserOpening>();
    opening->places = Browser::screenParams(request);
    browserOpening_ = opening;
    auto root = std::filesystem::path(Configuration::absolutePath);
    std::thread([opening, root] {
        Forms::Params folder;
        try { Browser::openingParams(opening->places, root, folder); }
        catch (const std::exception&) {}
        std::lock_guard<std::mutex> lock(opening->mutex);
        opening->folder = std::move(folder);
        opening->ready = true;
    }).detach();
}

void ManagerUI::applyPick(const Forms::Model::Result& result)
{
    if (!picking()) {
        // Back past the browser's screens to the field's, without asking (the
        // browser has nothing to lose), and give the field its value there
        bool moved = false;
        while (nav_.depth() > 1 && nav_.current() && nav_.current()->form == Browser::formId) {
            nav_.back();
            moved = true;
        }
        if (moved) {
            show();
        }
    }
    if (picking() && result.pickFor == paramOf(*nav_.current(), pickForParam)) {
        // A picker's Apply, or a file chosen for it (a file field with
        // pick="yes"): back one screen, as Back would, to the field's
        if (!requestBack()) {
            return;   // it says why
        }
    }
    const std::string before = model_.get(result.pickFor);
    model_.set(result.pickFor, result.pick);
    if (widget_) {
        if (model_.get(result.pickFor) != before) {
            widget_->markEdited();
        }
        widget_->invalidate();
    }
    setStatus(result.message, Forms::statusKind(result));
}

void ManagerUI::handleResult(const Forms::Model::Result& result)
{
    // Something else was done after a warning about leaving (an action, a
    // link; with either renderer): the next attempt to leave warns again
    leave_.reset();
    // A game to start: close (asking about unsaved changes first, like Close;
    // asking again leaves them), and RetroFE starts it once it's reloaded if it has to
    if (launches_.handle(result.ok, [this](bool discard) {
            if (discard) {
                leave_.arm(Manager::Leave::Close);   // warned last time: this time the changes go
            }
            return requestClose();
        })) {
        return;
    }
    if (result.ok && result.reload) {
        // Where to go once RetroFE is back: Manage on a screen
        if (!result.open.empty()) {
            const Navigator::Frame* frame = nav_.current();
            afterReload_.reopen({ result.open, Forms::openParams(frame ? frame->params : Forms::Params{}, result), result.message });
        }
        reloadRequested_ = true;
        close();
        return;
    }
    if (result.ok && !result.pickFor.empty()) {
        applyPick(result);
        return;
    }
    // After success an action can move to another screen, which then shows its message
    if (result.ok && result.back) {
        bool createdLauncher = nav_.current() && nav_.current()->form == "emulator-new"
            && model_.get("emulator:hasLaunchers") == "yes";
        if (!requestBack()) {
            return;   // it says why
        }
        if (createdLauncher && nav_.current() && nav_.current()->form == "manage" && widget_) {
            widget_->focusOn("system-add");
        }
    }
    else if (result.ok && result.replace && !result.open.empty() && this->form(result.open)) {
        // The screen the action ran on is done with (e.g. an add form): the
        // result takes its place, so Back goes to the screen before it
        const Navigator::Frame* frame = nav_.current();
        Forms::Params params = Forms::openParams(frame ? frame->params : Forms::Params{}, result);
        if (result.open == Browser::formId) Browser::replaceFolder(nav_, params);
        else nav_.replace(result.open, params);
        show();
    }
    else if (result.ok && !result.open.empty()) {
        const Navigator::Frame* frame = nav_.current();
        if (!push(result.open, Forms::openParams(frame ? frame->params : Forms::Params{}, result))) {
            return;
        }
    }
    if (open_) {
        setStatus(result.message, Forms::statusKind(result));
    }
    // Press it now: the next input becomes a token for result.capture
    if (open_ && result.ok && !result.capture.empty()) {
        float now = static_cast<float>(SDL_GetTicks()) / 1000.0f;
        if (pointerClickInProgress_ || (context_ && ImGui::GetCurrentContext() == context_ && ImGui::IsMouseReleased(0)))
            pointerClicks_.guard(SDL_GetTicks());
        captureEvents_.start();   // sticks held now must come back first
        capture_.start(now);
        captureBind_ = result.capture;
        captureAction_ = result.captureAction;
        capturePrompt_ = capture_.prompt(now);
        setStatus(capturePrompt_, Forms::StatusKind::Info);
    }
}

void ManagerUI::setStatus(const std::string& message, Forms::StatusKind kind)
{
    status_ = message;
    statusKind_ = kind;
    if (widget_) {
        widget_->setStatus(message, kind);
    }
    if (screen_ && !message.empty()) {
        screen_->setStatus(message, kind == Forms::StatusKind::Error, kind == Forms::StatusKind::Info);
    }
}

void ManagerUI::drawPage()
{
    if (open_ && page_) {
        page_->draw();
        if (keyboardPage_) {
            keyboardPage_->draw();
        }
    }
    if (open_ && screen_) {
        screen_->drawTargets();   // e.g. the theme editor's preview page, into its own texture
    }
}

void ManagerUI::render()
{
    const bool automationLine = open_ && automating();
    if (!context_ || (page_ && !automationLine) || (!open_ && !launchNotice_.visible())) {
        return;
    }
    ImGui::SetCurrentContext(context_);
    if (page_) {
        // A layout-drawn screen: only the automation's line goes over it
        ImGuiIO& io = ImGui::GetIO();
        ImGuiConfigFlags flags = io.ConfigFlags;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        drawAutomationLine();
        ImGui::Render();
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer_);
        io.ConfigFlags = flags;
        return;
    }
    if (!open_) {
        ImGuiIO& io = ImGui::GetIO();
        ImGuiConfigFlags flags = io.ConfigFlags;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.94f), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.85f);
        ImGui::Begin("##launch-notice", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + io.DisplaySize.x * 0.8f);
        ImGui::TextUnformatted(launchNotice_.text().c_str());
        ImGui::PopTextWrapPos();
        ImGui::End();
        ImGui::Render();
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer_);
        io.ConfigFlags = flags;
        return;
    }
    ImGui_ImplSDLRenderer2_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    if (screen_) {
        screen_->beforeFrame();
    }
    ImGui::NewFrame();

    if (screen_) {
        screen_->draw();
    }
    else {
        drawWindow();
    }
    if (automationLine && open_) {
        drawAutomationLine();
    }

    ImGui::Render();
    ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer_);
}

bool ManagerUI::takeReloadRequest()
{
    if (!reloadRequested_) {
        return false;
    }
    reloadRequested_ = false;
    launches_.reloading();   // a game waiting for this reload starts once RetroFE is back
    afterReload_.reloading();   // and Manage is shown once it's back
    return true;
}

bool ManagerUI::takeLaunchRequest(LaunchRequest& request)
{
    return launches_.take(open_, reloadRequested_, request);
}

void ManagerUI::returnFromLaunch(const LaunchRequest& request, const std::string& problem)
{
    if (!context_ || locked_) {
        return;
    }
    // A published index can validate the old stack while its refresh builds.
    launchReturn_.reset();
    // Where the user was, as far as the screens go: Manage > Games > the game
    open("manage");
    if (!open_ || !push("games", { { "collection", request.collection } })
        || !push("game", { { "collection", request.collection }, { "id", request.game } })) {
        return;
    }
    launchReturnWait_ = {};
    if (Manager::LaunchReturnWait::ready(library_ && library_->index(),
        library_ && library_->status().state == Library::Indexer::State::Building)) {
        finishLaunchReturn(request, problem);
        return;
    }
    launchReturn_ = std::make_pair(request, problem);
    // Back on the button that started it, so it can be started again
    if (widget_) {
        widget_->focusOn("game.launch");
    }
    setStatus("Getting your screens back...", Forms::StatusKind::Info);
}

void ManagerUI::finishLaunchReturn(const LaunchRequest& request, const std::string& problem)
{
    auto index = library_ ? library_->index() : nullptr;
    if (index && request.returning.restore(nav_, *index, [this](const std::string& id) { return form(id) != nullptr; })) {
        model_.restoreView(request.returning.providers);
        show();
    }
    // Back on the button that started it, so it can be started again
    if (widget_) {
        widget_->focusOn("game.launch");
    }
    setStatus(problem.empty() ? "Back from " + (request.title.empty() ? request.game : request.title) + "." : problem,
              problem.empty() ? Forms::StatusKind::Info : Forms::StatusKind::Error);
}

void ManagerUI::cancelLaunchReturn()
{
    // The user moved first: they stay on the usual screens, with the message
    // they'd have had anyway
    if (!launchReturn_) {
        return;
    }
    LaunchRequest request = launchReturn_->first;
    std::string problem = launchReturn_->second;
    launchReturn_.reset();
    setStatus(problem.empty() ? "Back from " + (request.title.empty() ? request.game : request.title) + "." : problem,
              problem.empty() ? Forms::StatusKind::Info : Forms::StatusKind::Error);
}

std::string ManagerUI::gameTitle(const std::string& collection, const std::string& game) const
{
    // The library's title (metadata), as the Games screens show it
    std::shared_ptr<const Library::Index> idx = library_ ? library_->index() : nullptr;
    int g = idx ? idx->findGame(collection, game) : -1;
    if (g >= 0 && !idx->games[static_cast<size_t>(g)].title.empty()) {
        return idx->games[static_cast<size_t>(g)].title;
    }
    return game;
}

void ManagerUI::setLocked(bool locked)
{
    if (locked && !locked_ && open_) {
        close();
    }
    locked_ = locked;
}

void ManagerUI::drawWindow()
{
    ImGuiIO& io = ImGui::GetIO();
    const Navigator::Frame* frame = nav_.current();
    if (!frame) {
        return;
    }
    const Forms::Form* shown = form(frame->form);

    // Dim the page behind the window
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 150));

    float width = std::min(io.DisplaySize.x - 40.0f * scale_, 760.0f * scale_);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, io.DisplaySize.y - 40.0f * scale_));

    // "###manager" keeps one window while the title changes with the form
    std::string title = (shown ? Forms::title(*shown, model_) : frame->form) + "###manager";
    if (focusNext_) {
        ImGui::SetNextWindowFocus();
        focusNext_ = false;
    }
    bool keepOpen = true;
    ImGui::Begin(title.c_str(), &keepOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

    // Changes waiting for a reload, as the page's title row shows them
    std::string pending = model_.get("info:pendingChanges");
    if (!pending.empty()) {
        ImGui::TextDisabled("%s", pending.c_str());
    }

    // The path to this screen, the screens before it as buttons going back
    // there (for the mouse: keys and pads move through the form as before)
    std::optional<size_t> crumbClicked;
    std::vector<std::string> path = crumbs();
    if (!path.empty()) {
        const std::string current = shown ? Forms::title(*shown, model_) : frame->form;
        const float spacing = ImGui::GetStyle().ItemSpacing.x;
        const float buttonPadding = ImGui::GetStyle().FramePadding.x * 2.0f;
        std::vector<float> widths;
        for (const std::string& crumb : path) {
            widths.push_back(ImGui::CalcTextSize(crumb.c_str()).x + buttonPadding);
        }
        const float separator = ImGui::CalcTextSize(">").x + spacing * 2.0f;
        Forms::CrumbFit fit = Forms::fitCrumbs(widths, ImGui::CalcTextSize(current.c_str()).x, separator,
                                               ImGui::CalcTextSize("...").x, ImGui::GetContentRegionAvail().x);
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
        ImGui::AlignTextToFramePadding();
        if (fit.ellipsis) {
            ImGui::TextDisabled("... >");
            ImGui::SameLine();
        }
        for (size_t i = fit.first; i < path.size(); i++) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::SmallButton(path[i].c_str())) {
                crumbClicked = i;
            }
            ImGui::PopID();
            ImGui::SameLine();
            ImGui::TextDisabled(">");
            ImGui::SameLine();
        }
        ImGui::PopItemFlag();
        ImGui::TextUnformatted(Forms::ellipsize(current, fit.title, [](const std::string& text) {
            return ImGui::CalcTextSize(text.c_str()).x; }).c_str());
    }

    if (shown) {
        bool armed = view_.confirmationArmed();
        view_.draw(*shown, model_);
        if (!armed && view_.confirmationArmed() && ImGui::IsMouseReleased(0)) pointerClicks_.guard(SDL_GetTicks());
    }
    else {
        ImGui::TextWrapped("This form couldn't be loaded. Check the log for details.");
    }

    std::optional<Forms::Model::Result> result = view_.takeResult();

    if (!status_.empty()) {
        ImGui::Spacing();
        // Red for errors, green for successes, the plain text colour when nothing happened
        ImVec4 color = statusKind_ == Forms::StatusKind::Error ? ImVec4(1.0f, 0.45f, 0.4f, 1.0f)
                     : statusKind_ == Forms::StatusKind::Info  ? ImGui::GetStyleColorVec4(ImGuiCol_Text)
                                                               : ImVec4(0.5f, 0.9f, 0.5f, 1.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextWrapped("%s", status_.c_str());
        ImGui::PopStyleColor();
    }

    // The bar: a picker's Apply, then the back button at the right end
    bool goBack = false;
    bool apply = false;
    bool deeper = nav_.depth() > 1;
    const bool picker = view_.picker().active();
    const std::string backText = backLabel();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s: Settings    Esc: %s", SDL_GetScancodeName(toggleKey_), deeper ? "back" : "close");
    const float padding = ImGui::GetStyle().FramePadding.x * 2.0f;
    float backWidth = ImGui::CalcTextSize(backText.c_str()).x + padding;
    float applyWidth = picker ? ImGui::CalcTextSize("Apply").x + padding + ImGui::GetStyle().ItemSpacing.x : 0.0f;
    ImGui::SameLine(ImGui::GetContentRegionMax().x - backWidth - applyWidth);
    if (picker) {
        const std::string problem = view_.applyProblem();
        ImGui::BeginDisabled(!problem.empty());
        apply = ImGui::Button("Apply");
        ImGui::EndDisabled();
        if (!problem.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", problem.c_str());
        }
        ImGui::SameLine();
    }
    goBack = ImGui::Button((backText + "###back").c_str());

    ImGui::End();

    if (ImGui::IsMouseReleased(0) && keepOpen && !goBack && !crumbClicked) leave_.reset();

    // Navigating replaces the form being drawn, so only once the window is done
    if (!keepOpen) {
        requestClose();
    }
    else if (goBack) {
        // As Escape: a question waiting for Yes is put away first
        if (!view_.cancelConfirm()) requestBack();
    }
    else if (crumbClicked) {
        backTo(*crumbClicked);
    }
    else if (apply) {
        handleResult(view_.picker().apply());
    }
    else if (result) {
        handleResult(*result);
    }
}

// --- Automation (retrofe --automate) -------------------------------------------------------

void ManagerUI::automate(Automation::Session::Options options)
{
    automation_ = std::make_unique<Automation::Session>(std::move(options));
}

int ManagerUI::endAutomation()
{
    if (!automation_) {
        return Automation::ExitSucceeded;
    }
    automation_->stop();   // when it's still going (the window was closed): its report says Stopped
    return automation_->exitCode();
}

bool ManagerUI::takeQuitRequest()
{
    bool quit = quitRequested_;
    quitRequested_ = false;
    return quit;
}

void ManagerUI::updateAutomation()
{
    if (!automating() || askingToStop_) {
        return;   // a question waiting holds the recipe where it is
    }
    automationTarget().ui = this;
    automation_->advance(automationTarget(), Automation::Runner::Clock::now());
    if (automation_->done()) {
        finishAutomation();
    }
}

void ManagerUI::finishAutomation()
{
    askingToStop_ = false;
    if (automation_->quitWhenDone()) {
        // As quitting does: the changes are saved, and there's no reload to come back from
        close();
        reloadRequested_ = false;
        afterReload_.clear();
        quitRequested_ = true;
        return;
    }
    // Shown where the recipe ended. An error (it stopped at a failure) holds the
    // reload until the next press; anything else survives the reload that follows
    // (update() hands status_ to AfterReload)
    if (open_) {
        setStatus(automation_->outcome(), automation_->outcomeIsError() ? Forms::StatusKind::Error
                                        : automation_->exitCode() == Automation::ExitSucceeded ? Forms::StatusKind::Success
                                                                                              : Forms::StatusKind::Info);
    }
}

bool ManagerUI::automationInput(const SDL_Event& e)
{
    switch (e.type) {
    case SDL_KEYDOWN:
        if (!e.key.repeat) {
            if (e.key.keysym.sym == SDLK_ESCAPE) {
                // Escape is usually the Back control too: this press is dealt with here, not again in navigate()
                navHeld_[static_cast<size_t>(Manager::ImGuiScreen::Control::Back)] = true;
                automationBack();
            }
            else {
                askingToStop_ = false;   // anything else carries on
            }
        }
        return true;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_FINGERDOWN:
        askingToStop_ = false;
        return true;
    case SDL_TEXTINPUT:
    case SDL_TEXTEDITING:
    case SDL_MOUSEWHEEL:
    case SDL_MOUSEMOTION:
    case SDL_FINGERMOTION:
        return true;
    default:
        // Releases (so nothing stays held), pads (their Back is read in
        // navigate()) and devices coming and going reach RetroFE's input
        return false;
    }
}

void ManagerUI::automationBack()
{
    if (!askingToStop_) {
        askingToStop_ = true;
        LOG_NOTICE("Automation", "Asked whether to stop");
        return;
    }
    askingToStop_ = false;
    LOG_NOTICE("Automation", "Stopped by the user");
    automation_->stop();
    finishAutomation();
}

void ManagerUI::drawAutomationLine()
{
    // On the foreground draw list, so it's over the screen whatever window has focus
    ImGuiIO& io = ImGui::GetIO();
    const std::string text = askingToStop_ ? "Stop the automation? Press Escape (or Back) again to stop it, anything else to carry on."
                                           : automation_->progress();
    const float padding = 8.0f * scale_;
    const float wrap = io.DisplaySize.x * 0.8f;
    const ImVec2 size = ImGui::CalcTextSize(text.c_str(), nullptr, false, wrap);
    const ImVec2 at((io.DisplaySize.x - size.x) * 0.5f, padding * 1.5f);
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    draw->AddRectFilled(ImVec2(at.x - padding * 1.5f, at.y - padding), ImVec2(at.x + size.x + padding * 1.5f, at.y + size.y + padding),
                        IM_COL32(16, 20, 28, 235), 6.0f * scale_);
    draw->AddText(ImGui::GetFont(), ImGui::GetFontSize(), at,
                  askingToStop_ ? IM_COL32(255, 205, 90, 255) : IM_COL32(235, 240, 245, 255), text.c_str(), nullptr, wrap);
}
