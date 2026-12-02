# Decisions and open items

Decisions made while building the fork, mostly without waiting for review.
Each one lists the options considered, what was chosen and why, so any of
them can be revisited. **Open** items still need your input; everything else
is decided but can be changed. Newest rounds are added at the end of each
section.

Status: **Decided** (chosen, can be revisited), **Open** (needs your input),
**Deferred** (agreed to leave for later).

## Needs your input

| Item | Question |
|------|----------|
| [M22](#m22-design-review-choices-round-12--decided-the-look-is-yours-to-judge) | Round 12 has landed: does the two-pane Manage look in Aeon Nox (list left, help/art right) work for you, at 16:9 and 4:3, and do the other design-review choices feel right in use? VERIFY.md "Manage look (round 12)" lists what to look at. |

Behaviour that still needs a check on a real setup is tracked in
[VERIFY.md](VERIFY.md).

---

## Layout and look

### L1. Where Aeon Nox comes from — Decided
- Options: the copy in OnesaUCE/One Saucier installs; RetroFE's original
  repository (phulshof/RetroFE); the FunKey-Project fork.
- Chosen: **phulshof/RetroFE**, folder `Package/Environment/Common/layouts/Aeon Nox`,
  commit `9f9230d09cbd4dae074b9465ca090567fd0623e7` (2023-04-15).
- Why: you asked for the official version. It's the upstream RetroFE copy,
  licensed with RetroFE (GPL-3.0), with the author's credits intact.

### L2. Aeon Nox is the default layout, shipped with the build — Decided
- Options: (a) keep the built-in layout as the default and offer Aeon Nox
  through the Catalog; (b) ship Aeon Nox in `layouts/` with the build and make
  it the default (`layout = Aeon Nox` in the built-in settings).
- Chosen: **(b)**. Without a `layouts/Aeon Nox` folder RetroFE still falls
  back to the built-in layout, so a truly bare exe keeps working.
- Why: you asked for Aeon Nox as the default. Shipping it beside the exe is
  part of the build, not a downloaded CoinOPS build, so the "runs bare" goal
  still holds.
- Consequence: the test install `E:\Storage\OneSauce` now gets
  `layouts\Aeon Nox` copied alongside `retrofe\` when builds are deployed. It
  stays otherwise bare (no settings, collections or catalog).

### L3. The Arcades layout stays in the repository — Decided
- It's upstream CoinOPS's default and harmless to keep; removing it would make
  merging upstream harder. It's no longer the default. Its Scout fonts and
  manufacturer logos have unclear redistribution terms, so if the fork ever
  publishes its own packages it may be worth dropping it from them (see L4).

### L4. Fonts and artwork with unclear licences — Partly resolved, rest Deferred
- **Your answer (2026-10-24): not for now.** The panel images and intro stay
  as they are; revisit before publishing release packages.
- **Your answer (2026-11-27): still deferred, and the fork is not
  commercial.** Raised again because the public `management-ui-latest`
  pre-release already carries `layouts/Aeon Nox` (panels, intro, sounds), as
  upstream RetroFE's own releases do; that's accepted. Being non-commercial
  means the panels' possible CC BY-NC-SA 4.0 terms are met as long as the
  credit (NOTICE.txt) stays and changed panels keep that licence. What's left
  before a public release: the intro and sounds' unknown origin, and leaving
  Arcades out of packages.
- **Fixed in round 1:** Aeon Nox's `MC360.ttf` turned out to be Ubuntu
  Condensed shipped without its licence (removed; Roboto Condensed used
  instead). Its `BebasNeue.ttf` 1.002 had a no-redistribution EULA (replaced
  with the OFL release), and its `OpenSans.ttf` had no licence data (replaced
  with Open Sans Condensed built from the OFL font; Open Sans has no Reserved
  Font Name). Every font now has its licence beside it, copied verbatim from
  google/fonts. The Home icons and logos were drawn for the fork by a script
  (`Scripts/aeon-nox/`).
- **Open:** (a) Aeon Nox's panel images (wall, floor, info bars) are credited
  to Kodi's Aeon Nox skin, which is CC BY-SA 3.0 (to Jan 2014) and
  CC BY-NC-SA 4.0 since — if upstream copied them from a newer skin, they're
  NonCommercial. (b) `video/intro.mp4` (a Street Fighter II-style "RETRO FE"
  logo, Earth footage and music) and the theme's sounds have no recorded
  origin; upstream RetroFE ships them. Both are fine for personal use;
  before publishing release packages, consider redrawing the panels and
  replacing the intro with a static splash. NOTICE.txt in the layout records
  all of this.
- Arcades (upstream's default) still has Scout fonts and manufacturer logos
  of unclear terms; recommendation unchanged: leave it out of release packages.

### L5. Menu pages: a theme-wide `_menu` page — Decided
- Stock RetroFE picks a page per collection by name, so a theme could only
  style the top menu as "Main"; other menus got the games page.
- Chosen: a small engine rule. A collection whose items are all collections
  and has no page of its own uses `layouts/<L>/collections/_menu/layout/`.
  Collection-specific pages and `layoutFromAnotherCollection` still win.
  Aeon Nox's systems strip lives there.

### L6. Form pages follow the layout variant — Decided
- Management screens now use the same page variant as collections
  (`randomLayout`, e.g. `layout 4x3`), so a 4:3 setup gets 4:3 forms instead
  of squashed 16:9 ones. Aeon Nox ships 4:3 versions of all its pages.

### L7. The packaged `settings.conf` uses Aeon Nox — Decided (was Open)
- `Package/Environment/Common/settings.conf` (the upstream-style package)
  kept `layout=Arcades`, because its bundled collections were made for it.
- **Your answer (2026-10-24): switch.** It now says `layout=Aeon Nox`, like
  installs RetroFE creates itself. Arcades stays in the repository (L3).

---

## Manage screens

### M1. "Collections" in the request is named "Menus" in the UI — Decided
- Your list said *Collections*; your description called the same thing
  *Menus* (the top menu, sub-collections and menus of menus).
- Options: "Collections", "Menus", "Menus & Collections".
- Chosen: **Menus**. In RetroFE every list is a "collection", including
  systems, so "Collections" would blur Menus and Systems.

### M2. Detail screens drill down with links instead of tiles — Decided
- One Saucier shows a details screen as scrollable tiles. Here a details
  screen is a form; each tile becomes a **link** row (with a short status on
  the right, e.g. "Media — 4 of 7") that opens its own screen. Back returns.
- Why: your suggestion; it works with any controller and any layout, and each
  sub-screen can be styled separately.

### M3. One navigation stack for all screens — Decided
- Screens open on top of each other (Manage → Games → a game → Media) and
  Back returns to the previous one with its selection kept. F10 still opens
  Settings from anywhere.

### M4. Separate screens per entity, not One Saucier's single search — Decided
- One Saucier's Manage is one search with a strip of kinds (Games, Systems,
  Collections, …) and checkable tables with batch actions.
- Options: copy that; or one hub with a screen per entity.
- Chosen: **a hub with a screen per entity**, as you listed them. Tables with
  checkboxes and batch actions suit a mouse, not a controller on a cabinet; a
  list of results per entity reads well in a layout. Batch actions are
  deferred.

### M5. Edits are written when you press Save, not live — Decided
- One Saucier writes every edit immediately and groups them into named,
  switchable "customizations".
- Options: live writes; Save per screen; customization overlays.
- Chosen: **Save per screen** (the forms already work this way for Settings),
  with a backup of each original before its first change and a Reset. The
  customization overlay system is One Saucier's own and is left out.

### M6. Metadata edits go to a per-user override layer — Decided
- RetroFE's `meta.db` is only a cache rebuilt from `meta/hyperlist/*.xml`,
  which content updates overwrite, and its import never deletes rows.
- Options: edit the shipped XML in place (as One Saucier does); write only
  `meta.db`; a user override file RetroFE imports after the shipped ones.
- Chosen: **an override layer** imported last, plus an immediate `meta.db`
  update. Edits survive content updates and are easy to reset (delete the
  override). The library agent picks the exact file format and records it.

### M7. Videos are systems with a video preset — Decided
- Stock RetroFE has no video collections, and One Saucier's Videos are
  online-catalog rows only.
- Chosen: a video collection is a system whose extensions are video types,
  whose launcher is a player, marked `type = videos` in its `info.conf`. The
  Videos screen lists those and reuses the Systems screens. In-page playback
  (jukebox mode) can come later.

### M8. Emulators means launchers, read-only first — Decided
- RetroFE has no emulator entity; a launcher is an executable plus arguments.
  One Saucier doesn't let users edit executable or arguments either.
- Chosen: the Emulators screen lists launchers (global, per collection and
  local), what uses them, and unresolved names. Adding a launcher (executable
  from a file picker, arguments from presets) comes after the read-only views.
- **Round 7: launchers are now edited in place** [keeping them read-only,
  which meant duplicating a launcher and repointing every system to change
  one argument]. Only the edited lines change; the screen says which systems
  and games the change reaches, and the original can be put back. Global
  launchers can be renamed with a preview: the file in every
  `launchers.<os>` folder and every `launcher =` reference (alternatives
  included) and per-game launcher file are rewritten, all or nothing.
  Collection and local launchers aren't renamed (a collection's launcher is
  named by its folder).

### M9. Writes go where stock RetroFE reads, even on OnesaUCE data — Decided
- OnesaUCE data uses keys stock RetroFE ignores (`media.basePath`,
  `menu_supported.txt`, comma launcher lists). Screens read them to show the
  right media and launchers, but only write stock files. On a OnesaUCE install,
  menu edits would be undone by its own frontend, which regenerates `menu.txt`;
  that install isn't this fork's target.

### M10. Editing hand-made themes — Decided (was Open)
- One Saucier's editor generates layouts from a widget-based project; it can't
  open hand-made layouts (it ships pre-converted examples made by a 2,183-line
  Python importer). Aeon Nox, the default, is hand-made.
- Options: (1) port the editor as-is: new themes, duplicates of editor-made
  themes; (2) also port the importer (2–3 rounds, lossy by design); (3) add a
  simpler "layout-native" mode that moves and resizes the elements of any
  existing layout file, keeping everything else.
- Chosen: **(1) and (3)**, done in rounds 2–4. Editor-made themes open One
  Saucier's widget editor; hand-made themes (Aeon Nox, anything else in
  `layouts/`) open a **layout editor** that moves, resizes and edits the
  attributes of existing elements in place, changing only the bytes of the
  values you edit (comments, formatting and line endings stay), with the
  original kept in `manage/backups/layouts/`. Adding new elements and
  editing animations there are later steps. (2), the importer, isn't
  planned. Status: **Decided**, unless you'd rather have (2).
- Layout editor details: moves write the exact delta (positions that aren't
  whole get up to 2 decimals), only the axes you drag are written (so
  `x="center"` survives a vertical drag), restoring the original is refused
  when the file changed elsewhere and can be undone, and pages written by
  the widget editor aren't opened there.

### M11. The theme editor is drawn with ImGui — Decided
- It's a canvas editor (drag handles, overlays, colour pickers, dropdowns),
  which doesn't fit row-based forms. The Themes list stays a form; Edit opens
  the editor as an ImGui screen inside the manager, previewing with RetroFE's
  own page builder. Driving it with a controller can come later.

---

### M12. Round 2 screen decisions — Decided
Each section's agent chose these; the alternatives are in brackets.
- **Games: story text is edited on one line**, with ` | ` between paragraphs
  [read-only plus replace-from-file; a multi-line field, which forms don't
  have yet]. A story that already contains `|` can only be replaced from a
  file, so nothing is rewritten by accident. A multi-line text field would
  remove this limit (later).
- **Games: favourites are per page.** RetroFE keeps favourites in the list of
  the page you were on, so a game shown in a merged collection has a
  favourite toggle for each page that shows it [only its own system's list,
  which merged pages never read].
- **Games: file lookups run in the background** (media slots, search
  thumbnails), so slow USB drives don't stall the screen.
- **Systems: delete only empty systems made here.** A system can be deleted
  when its folder holds only settings, art and playlists, its games folder
  isn't inside it, and no `menu.xml` lists it; the whole folder moves to
  `manage/backups/deleted/` [never delete; delete anything empty].
- **Systems: playlists RetroFE won't show** (because of `cyclePlaylist`) are
  pointed out, with a one-step "Show it in RetroFE".
- **Videos:** collections marked `type = videos` appear only under Videos;
  "This is a video collection" on a system's Info screen moves it. New video
  collections share one `VideoPlayer` launcher (VLC or mpv).
- **Menus: deleting a menu moves its entries up** into the menus that list it,
  in its place [refuse unless empty; delete the entries too]. Menus listed by
  a `menu.xml` or `collectionLaunchers` can't be changed here (writing a
  `menu.txt` would hide the XML).
- **Menus: every entry and source has its own screen** [buttons on the list
  with a "selected entry" choice], which works better with a controller.
- **Menus: a new menu gets `settings.conf`, `info.conf` and `menu.txt`**;
  without `settings.conf` RetroFE logs an error at start.
- **Emulators: existing launchers stay read-only**; "Duplicate and edit" opens
  the add form filled in [edit launchers made in Manage until used]. New
  launchers write paths inside RetroFE's folder as `%RETROFE_PATH%\…`, and
  names must be plain ASCII (RetroFE reads launcher file names in the ANSI
  code page) and can't shadow another launcher (RetroFE looks up local, then
  collection, then global launchers).

### M13. Theme editor screen choices — Decided
- **The editor is a screen in the normal navigation stack** (behind a small
  `ImGuiScreen` interface), so Back, F10 and unsaved-changes warnings work as
  elsewhere; leaving with unsaved changes always asks Save / Don't save /
  Cancel [the forms' "leave again to discard"].
- **Use this theme requires a `splash.xml`** for every theme: RetroFE can't
  start on a theme without one. The editor writes a simple splash page on
  every save unless the theme has its own.
- **Use is refused for an editor theme with no wheel**, and Delete for the
  theme in use.
- **Automated editor checks use a one-shot `-editorScript <file>` option**
  [an environment variable, which could linger and re-run saves]; a banner
  shows while a script runs. ImGui can't be driven by posted key messages.
- **Pages the engine would crash on are reported, never built** — see R3 for
  the engine fix.

### M14. Round 3 choices — Decided
- **Multi-line fields are `multiline="yes"` on `<text>`** [a new element],
  so they keep every text attribute; Enter adds a line, Ctrl+Enter keeps,
  Escape cancels, and the on-screen keyboard's Done keeps.
- **Start this game reloads first when changes are waiting** [refuse; launch
  on the old settings], is refused while a Catalog install runs, launches
  from the game's own system page, and reopens Manage on the game afterwards
  [return to the page].
- **Hidden games are found with a search toggle** [a list per system].
- **A bare install gets settings.conf when Manage closes with changes**
  [in each section; changing the start-up check], as the Catalog already did.
- **Back after creating something goes to the list** (the new screen replaces
  the add form) [back to the filled-in form].
- **Program lookup on Windows:** RetroFE's folder first, then the system path
  (as Windows' SearchPath does), shared by launching and Manage's checks.
- **Theme templates show the page this engine actually uses**, not One
  Saucier's inheritance down the menu tree [inheritance, which RetroFE never
  shows]; a whole menu branch can be put on a template in one step.
- **The theme editor's file chooser stays inside RetroFE's folder**, with the
  system dialog as a second option; fonts go to `fonts/`, the rest to
  `assets/`.
- **A `<menu>` without `<itemDefaults>` gets empty defaults with a warning**
  [skip the menu; null checks everywhere].

### M16. Round 5 choices — Decided
- **Videos play in RetroFE only with `play = here`** in info.conf [treating no
  line as "here", which would change existing collections]. Manage writes it
  for new video collections and offers "Plays: In RetroFE / With an external
  player" on the Playback screen.
- **The player is a page of its own** (`player.xml`, then `_videos`, then
  built-in) drawn in place of the list [pushing it onto RetroFE's page stack].
  Left/Right are previous/next, Up/Down seek by 5%.
- **A video collection previews its own files** when it has no video artwork
  (done in the engine, so hand-made collections get it too).
- **`collections/_videos/layout/`** styles every video collection without
  pages of its own, checked before `_menu`.
- **Layout editor palette writes RetroFE's own XML** [the widget library's
  fragments], placed after the selection and styled like its neighbours;
  files go next to the page that uses them, so paths work whatever theme is
  active.
- **Log levels:** menus and merged collections without settings log INFO; a
  system missing its settings or launcher still warns.

### M17. Round 6 choices — Decided
Theme editor with a controller:
- **Panels and dialogs use ImGui's own gamepad navigation**, fed RetroFE's
  mapped controls [One Saucier's per-row decisions, which would mean
  rewriting both editors' panels; ImGui keyboard navigation, which would make
  the real arrow keys move focus and nudge the canvas at once]. The SDL
  backend's own gamepad reading is off while an editor is open, so a mapped
  pad can't act twice.
- **Canvas modes: Select cycles Pick → Move → Resize**; Back returns to Pick;
  a run of nudges is one undo step. One Saucier's Edit mode was left out (the
  properties panel has the keyboard).
- **Bigger steps come from holding a direction** (grid, ×4, ×10) [a held
  modifier, which most cabinets have no spare control for]; Shift with a
  mapped arrow still gives ×10 on a keyboard.
- **The editors draw their own on-screen keyboard** with the same keys as the
  layout one [the layout's keyboard page, which would show the edited
  theme's style under the editor window]. Colours are typed as hex.
- **Mapped letter keys stay controls** (with the shipped controls.conf B is
  Back, M/N pick previous/next) — documented rather than filtered, since on a
  cabinet those are the keys the encoder sends.

RetroArch settings:
- **One provider and one set of screens for games and systems**, logic in
  `Library/RetroArch` [a provider per section].
- **Save/Reset like the other Manage screens** [One Saucier's
  write-on-change].
- **A game's file keeps only values that differ from what it overrides**;
  files left equal to what they shadow are deleted (backed up). A core-wide
  `.opt`/`.rmp` is deleted only when empty, since RetroArch writes full files.
- **Unknown cores fall back to the core's `.info` name, marked unconfirmed**
  until a folder RetroArch made confirms it [One Saucier's rule of offering
  nothing outside its hand-checked table]. Table rows that couldn't be
  confirmed (gw, fuse, blastem, bsnes, duckstation, kronos) were moved to the
  fallback, since a wrong row is shown as certain.
- **No RetroFE reload after a RetroArch write**: RetroArch reads these files
  each time it starts a game.
- **The RetroArch link is hidden for launchers outside RetroArch** and shown
  with a reason ("RetroArch not found", "Core not known") otherwise.
- Not checked against a real RetroArch install yet: the "Default (…)" values
  and "first line wins" come from reading RetroArch's source. Worth one check
  on a cabinet.

QA follow-ups:
- **Play counts stay upstream's rule** (counted only when
  `lastPlayedSkipCollection` is set) [counting always, which would start
  writing last-played files on existing installs]. Manage says "Not counted
  (…)" with the reason instead of "Never". A launch that fails to start no
  longer counts.
- **Launch working folder:** a launcher without `currentDirectory` runs in its
  program's folder, or for a bare name in the folder it was found in on the
  path — except Windows' own `cmd.exe`/`powershell.exe` (and system programs
  on Linux/macOS), which run in RetroFE's root so relative arguments keep
  working.
- **A negative `selectedOffset` counts back** (-1 is the previous item), a
  deliberate change from upstream, where -1 showed the next one. No shipped
  layout uses it.

### M18. Round 7 choices — Decided
Saves:
- **Only RetroArch games have a Saves screen** [a per-launcher saves-folder
  setting matched by file name]. MAME and most standalone emulators keep a
  folder per game or per system, so matching by name would be wrong for the
  common cases; others say "Not known for this emulator".
- **Backups are snapshots under `<root>/manage/saves/<collection>/<game>/<time>/`**
  [reusing `manage/backups`, which keeps one original per file]. Kept until
  deleted; restoring backs up the current files first.
- **Files match by the game's exact name plus a known save or state
  ending**, ignoring case on Windows and other case-insensitive drives;
  games sharing a name (and so the same save file) are pointed out.
- **Save folders follow RetroArch's source as read** (the reviewer read it
  differently): "in content folder" swaps the folder for the game's folder
  and sorting still adds sub-folders inside it; an empty or invalid folder
  setting keeps RetroArch's default saves folder. Worth one check on a real
  install, with the RetroArch settings in M17.
- **Unknown `%VARIABLES%` in a launcher are refused** unless the program is
  the command prompt or a batch file, which expands its own (`%APPDATA%`).

Theme editors:
- **A selection is a list whose last pick is the primary** (the panel and
  the controller start from it) [an unordered set]. Groups move, align and
  space out but don't resize [proportional resize, which writes sizes nobody
  asked for]. A marquee takes only what's wholly inside, so it doesn't grab
  the full-page background.
- **Controller: hold Select and press a direction to add**, one per press
  [a dedicated key, which cabinets rarely have spare]; Select now acts when
  it's let go. Letter up/down cycle the resize handle.
- **Copying to the 4:3 page:** positions and sizes move by the same amount
  scaled to the other page (from where the run started, so small nudges
  don't drift); other values are copied only where both pages agreed; added
  or deleted elements and the page size are never copied [copying values as
  written, wrong for different page sizes; a live preview of both pages,
  too costly]. Wheel items pair by their offset from the selected item.

OnesaUCE themes:
- **`layout.lua` is read, not run** [embedding Lua, which would also need
  the other fork's page API, unknowable without its source]. Only a
  `build()` that loads one XML page is understood; XML beside a lua file
  wins. The lua hooks are not supported.
- **A malformed `transform` is ignored with a warning**, never the page;
  corners that cross over are refused.
- **`%RETROFE_PATH%` is expanded only where a path is resolved**, so
  Manage still edits settings exactly as written.
- **Self-update keeps installing its bundled layouts to `<root>/layouts`**
  even with `baseLayoutPath` set: its recovery runs before settings are read
  and only trusts folders inside the program's own. OneSauce doesn't use the
  bundled layouts.
- Left alone until their meaning is clear: case variants (`Height`,
  `maxwidth`), `reloadablePanningImage`, `<view ref>`, `onJumpEnter`,
  `pauseTime` and others listed in ONESAUCE-COMPAT.md.

### M19. Round 8 choices — Decided
- **An input RetroFE doesn't know is skipped with a warning** [stopping, as
  upstream did]. A control set but left blank (`quit =`) stays unbound, as
  upstream; the built-in default applies only when a control isn't set or
  none of its inputs works.
- **Built-in Select/Back use controller names first** (`joyA`/`joyB`), with
  buttons 0/1 only for joysticks SDL has no controller mapping for (a
  defaults-only `joyUnmapped…` form) [raw buttons for everything, which puts
  Select and Back on one button on some pads; controller names only, which
  leaves arcade USB encoders without buttons on a bare install]. A
  `joyButtonN` written in controls.conf still counts on every joystick.
- **Capture ends after five seconds, or by holding any input for two**
  [a reserved cancel key, which then couldn't be captured]. Every input can
  be captured, Escape included; controller names are kept over raw button
  numbers, without a pad number.
- **Saves go to the file the value comes from** (the last `controlsN.conf`
  that sets it, else controls.conf) [always controls.conf, which an
  override would hide], and apply at once after Save [after closing
  Manage], since the lock-out guard keeps that safe.
- **Open Settings stays keyboard-only**, F10 when controls.manager lists no
  key.

### M20. Round 9 choices — Decided
- **A media folder shows a random file** [always the first; a sequence per
  visit; the next when one ends]: the OneSauce file names imply no order
  (`ARCADES 1..9` beside `Psikyo 2; video`), RetroFE already has random art,
  and removePlaylist reaches every file. The evidence is in
  ONESAUCE-COMPAT.md. Manage's media screens don't show these folders yet.
- **Window close is ignored in kiosk mode and with a blank `quit =`**, which
  is how a cabinet says nobody may leave; the quit key itself still works in
  kiosk mode, as upstream. A close clicked while a game ran is dropped when
  RetroFE returns (it was meant for the game).
- **Twin page, destructive edits only on a sure match:** delete, removing
  animations and copying animations reach the 4:3 page only when the element
  there is surely the same one (not a wheel slot paired by place or one
  showing another file); otherwise the note says it stayed [propagating on
  every match tier, which can delete a different element]. Align and
  space-out are redone there with that page's own boxes [copying the moves
  in proportion, which misaligned them].
- **Guides snap within 6 pixels** to other elements' edges and centres and
  the page centre; the grid applies on the other axis; scripts get guides
  only when asked.

### M21. Round 10 choices — Decided
- **Replace on a folder-backed slot puts the file beside the folder**
  [also emptying the folder]: RetroFE's rule already makes the file win,
  nothing is removed unasked, and "Clear the folder" is one step away.
  Clear refuses a folder-backed slot; clearing the folder is its own button
  that asks first.
- **Menu lists keep one random pick per folder** while the list is shown
  [a fresh pick each time an item is drawn, which flickers while
  scrolling].
- **"Differs from the original" is decided by size and modification time**,
  reading both files only when the times differ [comparing contents every
  time, which re-read large videos every frame].
- **A game literally named `default`** shares the collection-wide fallback
  folder: per-file edits are allowed, clearing it or keeping only one file
  is refused.

### M22. Design review choices (round 12) — Decided, the look is yours to judge
From [UX-REVIEW.md](UX-REVIEW.md) section 6; the recommended option each time.
- **Paths: an in-RetroFE file and folder browser** driven by the controller
  for every path field, with the Windows dialog as a secondary "Browse with
  Windows…" row when a mouse is present [the Windows dialog plus typing,
  unusable on a cabinet; the browser only, losing a desktop convenience].
- **Save stays per screen (M5) but is pinned** at the bottom of the panel,
  with a mapped button that jumps to it [saving when leaving a screen; live
  writes like One Saucier].
- **"Apply changes now" on the Manage hub** (replaced by M56: changes apply by themselves), plus a "changes waiting"
  indicator on every Manage screen, besides applying when Manage closes
  [only on close; a reload after every save].
- **Manage gets a two-pane look in Aeon Nox:** the list on the left; help,
  art and a preview of the focused row on the right, layout-driven [one
  list panel, as before; tiles like One Saucier]. **This is a look you
  should judge** once it's built (see "Needs your input").
- **Home keeps its order** but lands on Browse after a reload when there's
  content, and on Manage on first run [your original Catalog / Settings /
  Manage / Browse order; Catalog as the default].
- **"Theme" everywhere in the UI** (the setting key stays `layout`).

### M23. Round 12 choices — Decided
Made while building the design review (M22); the option not taken in brackets.
- **"Browse with Windows…" needs a real mouse click in Manage** and use in
  the last 15 s; motion within a second of RetroFE moving the pointer itself
  and touch don't count [any mouse motion, which RetroFE's own pointer warps
  and trackballs triggered on cabinets; a setting]. A trackball or light
  gun's button still counts: VERIFY.md B2.
- **Slow drives:** drive letters list at once; labels and free space arrive
  per drive from a background fetch, kept 30 s, one at a time per drive;
  an empty card-reader slot drops out [asking every drive on the UI thread,
  which stalled on sleeping USB disks and lost shares].
- **Folder counts** ("212 files matching zip") for the first 50 folders of
  a listing, each capped at 10,000 entries, off the UI thread [every
  folder, a few per frame]. **No thumbnail for pictures over 8 MB**
  [decoding them off the UI thread: the widget owns the textures, so it
  waits for a later round].
- **One letter jump everywhere:** ASCII letters, case aside, with leading
  spaces skipped; anything else (digits, accents, `..`) is one `#` group;
  letter up goes to the previous letter's first row. The browser's own
  rules (digits as groups, up to the start of the current group first)
  were dropped when the branches met.
- **Note-only screens scroll** with Up/Down and page with Left/Right, for
  every form [turning the save files list into results rows only].
- **Genre, Players and Rating:** "Other…" comes right after "None" [a text
  field instead of the list past 30 values].
- **The Favourite toggle shows what was just written** until the library
  is re-read [waiting for the rebuild, which looked like a missed press].
- **The keyboard remembers only keys that type** (not Del or the cursor
  keys), so the next field doesn't start on Del.
- **Changes waiting** count each thing once, an action and its reversal
  included (adding then deleting a system is one change); Catalog installs
  count and are applied when Manage closes, like library edits.
- **One hint row** at the bottom of a form; what doesn't fit is cut [two
  rows, which cost a list row on every screen]. A link's help goes there
  when the page has no help panel (the built-in layout).
- **The page down/up controls jump to the pinned actions and back**, and a
  bare install maps them to the shoulders too [a new control].
- **`auto` window size** on a bare install: the largest 16:9 window within
  90% of the display's usable area, never below 640 x 360 [1280 x 720;
  windowed full screen].
- **The generator owns every Aeon Nox page:** the keyboard's height moved
  into `Scripts/aeon-nox/gen_layouts.py` (it had been edited in the pages),
  and the panel behind it follows the generator's margin rule.
- **Saving on Windows replaces files with a POSIX-semantics rename**
  (Windows 10 1607+, NTFS), which works while the library reads the file,
  and falls back to MoveFileEx where unsupported; both retry ten times,
  30 ms apart, on access or sharing errors [reads sharing delete access
  only, which wasn't enough; retries only]. Non-NTFS drives: VERIFY.md S1.

### M24. Round 13 choices — Decided
- **Letter up/down are built in** on the pad's left/right triggers and M/N
  (upstream's keys); the shoulders stay Page Up/Down [no built-in input,
  which made letter jump unreachable on a bare install; the shoulders].
  Typing M or N in a field on a real keyboard still types.
- **`primary="yes"` marks a form's main action** (Save, Add source, Add,
  Create...); only a pinned primary button that can run lights the green
  "Page down: ..." hint after an edit [the bar's first button, which on
  Sources was Check for updates].
- **Focus never lands on a guarded bar button by itself** (one that
  confirms, or the undo that just appeared): it goes back to the list, or
  to another bar button that isn't guarded; only when nothing else can
  take focus does it go to the guarded one, held until the user moves.
- **A full hint row drops navigation hints first** (letter jump, then
  paging; Back before the primary hint); a help text or can't-run reason
  is drawn last and cut to fit [dropping whole parts by priority].
- **Back from a game** (UX F8): the screens and each section's searches
  and filters are kept with the launch and put back, at once when no
  reload happened (the library from before still validates them), else
  once it's read again with "Getting your screens back..." meanwhile. A
  press cancels only if that input was released after the game ended, so
  a key or button still held from the game doesn't [cancelling on any
  input; a fixed grace time like Browse's 0.3 s]. Typed-but-unsaved text
  isn't kept.
- **Settings wording:** fullscreen and screen size apply the next time
  RetroFE starts (a reload keeps the window); Hide mouse applies on Save.

### M25. Round 14 choices — Decided (2026-10-29)
- **"Launchers" again** in Manage, not "Emulators" (your request); form ids
  and bindings keep their old names.
- **Launcher before system on a bare install:** "Add your first
  launcher/emulator" sits above "Add your first system" until a launcher
  exists. Once one does (created, or installed with an emulator, however
  many screens deep), the way back to the hub focuses "Add your first
  system".
- **The mouse is free by default:** `captureMouse` (default no) is the only
  thing that makes RetroFE grab the pointer [grabbing it always, as
  upstream does]. Settings has a toggle; it applies on Save.
- **One folder spec:** [FOLDERS.md](FOLDERS.md) is where everything goes;
  emulator programs live in `emulators/<name>/`, which the Catalog installs
  into.

### M26. Round 15 choices — Decided (2026-10-29)
- **Add a system: launcher first, as a choice** (Left/Right) with a
  separate "Download an emulator" link [a row per launcher, which on an
  install with many launchers or cores pushed the other fields off screen].
- **Suggestions from the launcher:** a core's info file (`systemname`,
  `supported_extensions`) or the built-in emulator's system and extensions
  (DuckStation: PlayStation; PCSX2: PlayStation 2; PPSSPP: PSP; Flycast:
  Dreamcast; MAME: Arcade) fill Name and Extensions until you type in them.
- **Default games folder per FOLDERS.md**, created on Add; `list.path` is
  written only for another folder.
- **Add games copies, never moves** (your answer: games are your own
  files; Catalog game packs come later). Existing names are skipped, not
  overwritten; companions of `.cue`/`.gdi`/`.m3u` come along, but only from
  the picked folder or below. Subfolders are kept only when the system's
  games are read from subfolders; otherwise games are copied flat so
  Browse finds them. Leaving the screen stops the copy cleanly.

### M27. Round 16 choices — Decided (2026-10-31)
- **The widget editor takes One Saucier v0.6.0's screen** (your request):
  four tiles, the Collection dropdown as a tree, a Template row with
  Change, and the grouped Add Widget dialog. The editor for hand-made
  themes is unchanged.
- **No layout inheritance, as in CoinOPS RetroFE:** a collection's page is
  its `layoutFromAnotherCollection`, else its own `collections/<c>/layout`,
  else `_videos` or `_menu` by type, else the theme's main page; nothing
  comes from the parent menu. So the editor never marks a page
  "(inherited)" [One Saucier's template inheritance]; "Also apply to the
  collections under ..." assigns the branch explicitly, once, and the
  dialog says the others keep their own page.
- **One scrolling menu per page,** as in One Saucier (older projects with
  two still open and edit).

### M28. Round 17 choices — Decided (2026-11-02)
- **A window never holds or moves the mouse** (your request: three monitors,
  usually windowed). `captureMouse` now only applies fullscreen; a
  `settings.conf` that turns it on (as older installs may) no longer traps
  the pointer in a window.
- **Fullscreen moves or captures the pointer only when it's already on
  RetroFE's monitor,** so starting RetroFE, or coming back from a game, never
  pulls the pointer off the monitor you're working on.
- **A Monitor choice in Settings** (`screenNum0`), applied at the next start
  like Fullscreen and Screen size; a missing monitor falls back to the first
  one with a warning instead of stopping RetroFE.
- ImGui's own capture while dragging in Manage is left as it is: on Windows
  it doesn't confine the pointer.

### M29. Round 18 choices — Decided (2026-11-22)
- **No Catalog in this phase** (your request): the Catalog, its sources and
  packages, emulator and core downloads and self-update are removed rather
  than hidden, so phase 1 is only what's needed to build a setup from
  scratch. Everything removed is at git tag `catalog-last`. Downloads and
  self-update went too (your choice): emulators are ones you install
  yourself, in `emulators/` (docs/FOLDERS.md).
- **Add a system's suggestions don't need the Catalog:** a short built-in
  table of standalone emulators by program file name, and RetroArch's own
  `info/<core>_libretro.info`. Names are cleaned so the form accepts them.
- **Old installs:** a `settings.conf` with `catalogPath`, a `catalog/`
  folder or old Catalog layout files are simply ignored; nothing deletes
  them.
- **Who did it:** the Codex worker stopped early three times on this job,
  so Claude Opus made the change, built and tested through the worker's
  test mode, and Claude Fable 5.1 reviewed it (your yes) before merging.

### M30. Round 19 choices — Decided (2026-11-23)
- **Test installs from your OneSauce copy** (your idea): the OneSauce share
  (`\\JOHN-DESKTOP\OneSauce`) is only ever read. Its files are copied
  into `fixtures\<name>\` on the test drive, never into the repo, which is
  public. The repo keeps only the list of paths.
- **Starter is NES, Genesis and MAME** (your OK). It has 32 games, picked
  for the cases a first setup meets. The MAME files are sets for RetroArch's
  `mame2003_plus` core, as in OneSauce, so the checklist uses that core and
  not current MAME.
- **Starting over keeps the old install:** `--reset` moves it to
  `backups\` and nothing of yours is deleted; only a build left half-copied by an interrupted deploy (`builds\<label>.partial`) is replaced.
- **Two gaps, noted and not fixed yet:**
  - Add games copies only games, so the checklist has you copy the artwork
    by hand.
  - A release ships no `meta\` game database, so MAME shows file names,
    Genesis artwork named by title doesn't match, and clones can't use
    their parent's artwork.

  Each could be a later round.
- **A larger install** (many systems, full lists) comes later, after
  Starter has been tried.

### M31. Round 20 choices — Decided (2026-11-25)
- **Less testing by hand** (your request): the first step is to test the
  first setup through Manage's own model, not by driving the real window.
  Real-window tests with screenshots on Windows CI, and a runner on your
  PC, are later options.
- **The launch is tested by starting a program:**
  - a small fake emulator (built only with the tests) records what it was
    given;
  - the code that works out the command moved out of `Launcher.cpp`
    unchanged, so the test and RetroFE share it.
- **Open question:** RetroFE starts the emulator even when the game's file
  can't be found, with an empty `%ITEM_FILEPATH%` and only a log line. It
  always has. Left as it is until you decide.
- **Who did it:** the Codex worker stopped early again (after about 2
  minutes), so Claude Opus wrote it, building and testing through the
  worker's test mode.

### M32. Round 21 choices — Decided (2026-11-25)
- **A missing game file stops the launch** (your yes): only when the
  launcher uses the file, so launchers that go by name are unchanged. Browse
  doesn't show the reason yet (it's in `log.txt`). Showing it there would be
  new screen work, left for later.
- **Review of rounds 19 and 20** (your yes): Claude Fable 5.1 found nothing
  serious. Every finding was checked, and all were fixed except two:
  - the SMB path of the setup script stays untested;
  - the first-setup test keeps its own copy of the step that starts the
    process. Its comments now say what that copy doesn't cover: absolute
    paths, the PATH lookup and non-`.exe` programs on Windows.

### M33. Round 22 choices — Decided (2026-11-25)
- **The Browse message shows for eight seconds** and goes when Manage opens or
  another game starts; keys keep working on the page meanwhile, so it never
  has to be dismissed.
- **Not in attract mode:** nobody is watching, and attract mode moves on by
  itself; the reason stays in `log.txt`.
- **On Windows it shows only when the program didn't start:** RetroFE ignores
  a Windows program's exit code, so quitting a game normally shows nothing.

### M34. Round 23 choices — Decided (2026-11-25)
- **Driven from outside, not by a test mode in RetroFE:** key presses are
  posted to the window as Windows messages (as earlier QA on the PC did), so
  RetroFE's real input code runs and nothing test-only ships in it. Mouse
  input to Manage isn't covered: posted clicks don't reach ImGui.
- **The starter install is what the first-setup test leaves behind**, not
  settings written by hand, so it can't drift from what Manage writes. Only
  two things are added: the test's own launch record is removed, and one NES
  game is listed without a file (`include.txt`) to show round 22's message.
- **A failing script is a warning for now**, not a failed build, until the
  scripts have passed for a few rounds; then it becomes a failure.
- **Fixed waits, plus a wait for the first drawn frame:** RetroFE logs
  almost nothing at its default level and its log is rewritten as settings
  load, so the scripts don't wait on log lines.
- **The OpenGL window flag (Windows only):** found by the first CI runs, which
  crashed before drawing. A product fix rather than a workaround on the
  runner, because a PC without a real OpenGL driver crashed the same way.
- **Noticed, not fixed:** at 960x540 (the runner's screen is 1024x768) some
  thin characters drop out of small text on Home ("v deos", "Ted s"). It is
  probably the half-size window; check Home on the PC at full size.

### M58. Rounds 49–50: Up/Down along the bar; setup automations on the test drive — Decided (2026-12-02)
Your report that Settings' Close couldn't be reached, and your request for three automations
(Bare back to its base state; Starter downloading emulators and adding a few systems; Large with
every emulator and core and as many systems as possible), with your answers to two questions.
- **Round 49: Up and Down move along a form's bar**, so Close (the back button) is reached from Save
  with Down, as Left/Right already did; Down past the last button goes round to the top.
- **Recipes run in RetroFE itself, on the PC (your choice).** Agents can't start programs on the PC,
  only use the drive, so the owner double-clicks a .bat there. `retrofe.exe --automate FILE` runs a
  recipe through Manage's own screens and actions in the window (real downloads, Add a system, Add
  games), so the automations test RetroFE rather than bypass it; a Python script writing installs from
  Linux would not have, and posted key presses break whenever a screen changes. Recipes are text
  (`open`, `set`, `action`, `wait`, `expect`, `each`, `if`, `capture`, `section`, `on-error`), checked
  whole before anything runs; each writes `<install>\automation\<recipe>-report.txt`, flushed per step,
  which agents read from the drive. The automatic reload waits until the last recipe ends. Escape
  twice stops a run. `--automate-quit` closes RetroFE with exit code 0/1/2 (CI uses it).
- **Reset deletes (your choice)**: base state is `base\` on the drive, a fresh install of the
  current build that every deploy rebuilds; `Reset RetroFE-<name>.bat` mirrors it into the install
  with robocopy, deleting everything else, no backups. `reset_test_install.py` does the same from
  Linux, copying every base file (a same-size file can still differ) with a kernel copy.
- **Starter** downloads RetroArch and the fceumm, genesis_plus_gx and mame2003_plus cores and adds
  NES, Genesis and MAME at the top level with the games in `fixtures\starter`, as the Starter
  checklist did by hand. The real RetroArch 1.22.2 Windows package ships core info files, so the
  launchers are RetroArch FCEUmm, RetroArch Genesis Plus GX and RetroArch MAME 2003-Plus.
- **Large** = Starter, then `large-emulators.txt` (every emulator Manage offers, every RetroArch core),
  then `large-systems.txt`: 66 of the share's 70 systems with roms, at the top level (no sub-menus or
  sub-collections, OneSauce's menus and layouts not used), named as OneSauce's folders, with games,
  artwork and metadata copied from `\\JOHN-DESKTOP\OneSauce`, smallest first (about 336 GB of games;
  PSP and SNES last). Each system uses the first of OneSauce's launchers with a Windows equivalent:
  the same libretro core, a renamed one (e.g. genesisplusgx -> genesis_plus_gx, vb -> mednafen_vb,
  xmil -> x1, the N64 build -> mupen64plus_next, DraStic -> melonDS), or the PPSSPP and Flycast
  downloads. Not added: Bally Astrocade and Emerson Arcadia 2001 (MESS cores not built for Windows),
  WoW Action Max (hypseus), OpenBOR (its own engine). Recipes skip what's done, so `Continue
  RetroFE-Large.bat` finishes an interrupted run without resetting; the file is generated by
  `make_large_recipe.py` from the share and the buildbot's core list.
- **RetroFE-OnesaUCE is gone** (you removed it): its fixture and README section went; the staging
  directives stay, as they're general.

### M57. Rounds 47–48: a OneSauce test install; arrow presses are queued — Decided (2026-12-02)
Your request for a bigger test in OneSauce's own setup, and your report from it.
- **RetroFE-OnesaUCE uses OneSauce's data as it is**, in OneSauce's folder layout (RetroFE root
  `appdata\retrofe`, exe in `appdata\retrofe\retrofe\`), so its `%RETROFE_PATH%/../..` paths work
  without edits. Only `layout = Aeon Nox` and `homeMenu = yes` differ (without Home there's no way
  into Manage). Menus are staged as `menu/<entry>.txt` files only, never `menu.txt`, which lists your
  test entries and wins over `menu/`. Round 47 has one entry per submenu: NES, ZX Spectrum, Game Boy,
  and the MAME games of 1 Fighting, Nichibutsu, Williams Classics and Trackball (230 games; 7 needing
  other emulators left out). Launchers are created in Manage, under the names OneSauce's collections
  use (lr-fceumm and so on). "Aeon Flux" in the request was taken to be Aeon Nox.
- **The staging tool** gained a `base_assets` source and manifest directives: `@target install`,
  `@root`, `@set`; `deploy_test_build.py` finds a nested root through `retrofe-root.txt`.
- **Lost arrow presses (your report): fixed in the input code.** RetroFE read input only when the menu
  had stopped and then looked only at the keys still down, so a tap made during a scroll or the
  highlight animations after it was lost: the menu stayed, and the next tap looked like a skip. On
  Windows CI, 9 of 27 human-speed taps were lost with our Aeon Nox and with OneSauce's settings alike.
  This is upstream's behaviour, not a fork change, and not OneSauce's ignored `algorithm` or its
  `minScrollTime="0"` (its slower scroll only loses more). Now presses are counted from input events
  and each moves the menu once when it can (at most 16 wait); holding a key still repeats and speeds
  up. Change: a press made while a page is changing now moves the new page once it's ready, where it
  was dropped; the `*InputClear` settings still clear them. Not changed: the Aeon Nox wheel drawing its
  neighbours at 20% opacity, which is the theme's design.

### M56. Round 46: tables, breadcrumbs, pickers, Add a launcher, changes at once — Decided (2026-11-29)
Your UI notes 1–8 after testing round 45, and your answers to three questions.
- **Lists can be tables** (`<results columns="Version|Status">`): Download an emulator and RetroArch
  cores show Version and Status (Installed, Not installed, Needs update); Launchers shows Used by and
  Status (Program missing, Windows only). "Global" and the program file left the Launchers list, as
  every launcher in it was global or said so in brackets: a system's own launcher is listed as
  "RetroArch (Nintendo SNES)" so same-named ones stay apart. Its screen still says where it's defined.
- **"Last checked at"** shows the date and time; the help note at the top of Download an emulator is
  gone. Errors from the check (offline, GitHub's hourly limit) still show as a note: Codex's patch had
  dropped them with the old line.
- **No confirmation or checksum warning on Install and Update** of emulators and cores (your answer:
  both). The checksum result goes to the log. Remove keeps its question, since it deletes files.
- **Breadcrumbs** replace the title: "Manage > Launchers > Add a launcher", earlier screens fainter
  (`crumbAlpha`), dropped from the left with "... >" when long; clicking one goes back there, with the
  usual leave warning.
- **The back button is the last button of the bottom bar**, labelled for the screen: "Cancel" when
  leaving drops edits or on a picker, "Close" on the first screen, else "Back"; a form can name it
  (`back="Done"` on the game filters). Select on it is Back. Page Down still jumps to the first other
  button, so Save stays one press away. On a screen with nothing to select, focus rests on it.
- **Pickers** (your answer: Select marks, Apply returns): a screen opened with `pickFor` marks a row
  with "*" on Select; Apply sets the value and goes back; Cancel leaves it unchanged. Generic, so any
  list can pick for any field.
- **Add a launcher picks its Emulator and Core**: "Download an emulator" is no longer a row of its own;
  Emulator opens the download list as a picker, with "Add Custom Emulator" (the file browser) first;
  Core is N/A unless the emulator is RetroArch and opens the cores list as a picker, with "Add Custom
  Core" first (added so a RetroArch you installed yourself can still get a core). Installing from a
  picker doesn't make a launcher of its own: the one being added is it. The RetroArch cores link is
  hidden in picker mode. Edit launcher has the same rows.
- **The "launcher hasn't been created yet" warning with Create greyed out:** a toggle switched on and
  back off counted as an edit, because the draft didn't list every field's starting value. Fixed: only
  values that differ from how the form started are unsaved. With the picker flow, choosing an emulator
  now fills the program and arguments, which the old download row never did.
- **Changes take effect at once** (your answer: reload by itself and come back): after a saved change
  RetroFE reloads and Manage reopens on the same screen, with the same screens under it and the same
  focus, with the message the save gave ("Created the launcher NES.", "Copied 12 games...") or
  "Applied 2 changes.". It waits while any screen in the stack has unsaved edits, text is being
  typed, or a download, Add games copy, input capture or library read is running. Screens whose
  launcher, game or system is gone are dropped once the library has been read again (the restore
  doesn't wait for it, so there's no freeze). "Apply changes now" is gone; closing Manage still applies
  anything waiting.
- **Smaller:** "Browse with Windows..." is the first row of the file browser but not focused first
  (`autofocus="no"`); row text is inset from the highlight's edge (`textInset`); labels with nothing
  beside them (hub links) use the whole row instead of being cut at the label column.
- **How it was built:** Codex did 46a and 46d; it quit early on 46b and 46c, which Claude Opus built
  in the worktree, tested in the worker.
- **Fixes from the review of round 46 (46e)** (Claude Fable 5.1, your yes; findings checked against the code first): the reload waits for 1.5 s without input of any kind
  (keys, pads, mouse, touch, typing), so quick repeated saves give one; it's also held by the theme
  or layout editor, an error message (until the next press or another screen), an open dropdown or
  an armed confirmation, and goes ahead by itself once that clears. "N changes waiting" shows only
  while it's held. Started add/new forms count as unsaved (Add a system, New menu, New theme, Rename
  launcher), as do a file chosen for a media slot, a new playlist's name and a folder chosen on Add
  games; Add a system still chooses the launcher installed from it after a reload (view state).
  The status is carried as the success or note it was (StatusKind has no warning kind: an error
  holds the reload instead). Searches and filters come back; focus on a results row is applied again
  once the library is read, unless the user pressed something. Pickers: Page Down goes to Apply; a
  typed path is picked; Add Custom Emulator/Core browse from the current file's folder; an install
  only marks its row on the picker it started from. Edit launcher (and a copy) reads the RetroArch,
  file and MAME presets back from the arguments. Messages say "RetroFE reloads to show it" rather
  than "when you close Manage". Codex made a partial pass; Claude Opus completed and corrected it.

### M55. Round 45: fixes from the review of rounds 42–44 — Decided (2026-11-29)
An adversarial review (Claude Fable 5.1, your yes) of rounds 42–44; its findings checked against the
code before fixing. No crashes or races were found; the download bars, confirmation wrap, cores paging
and dropdown met the requests.
- **The pointer shows when the mouse is used** on layout-drawn screens, because packaged installs ship
  `hideMouse=true` and clicks were landing under an invisible pointer. Keys or a pad hide it again when
  hideMouse is on; a left click while it is hidden only shows it.
- **A mouse button mapped to a control is that control** on layout-drawn screens (a trackball's
  `select = mouseButtonLeft`); only unmapped buttons act at the pointer. Round 43 had taken every
  press for the form. No default mapping uses mouse buttons. **ImGui screens** (the theme editor
  above all) keep the mouse as before, mapped buttons and double clicks included; Codex's patch had
  changed them too, and that was taken out.
- **Double clicks are dropped**, and so is a second click within 300 ms of one that changed the
  screen, armed a confirmation or started a "Press it now" capture, so a double click can't arm and
  confirm Remove, or enter a folder and pick what's under the pointer in it.
- **Select, Left and Right do nothing on a disabled row or button** that a click focused (it was
  possible to toggle "Capture mouse" in a window).
- **A click outside the text being edited keeps the text and then acts**; a click on the field
  itself keeps editing.
- **The title row with "< Back" is pinned** above the scrolling rows, like the bar below them.
- **The wheel scrolls** three rows a notch (it moved focus before) and uses SDL's value as given,
  which already follows the OS's natural-scrolling setting. Focus moves only if it would leave view.
- **Mouse input resets "leave again to discard"**, as keys do.
- **Add games progress is by bytes**; it was by files and ran one file ahead.
- **The on-screen keyboard takes clicks and taps** (45d): it opens for every edit by default, and
  while it was up every click was ignored, so a mouse or touch user who clicked a text field was
  stuck. A click on a key presses it (quick repeats included, for "ll"); a click outside finishes
  the typing and acts on the form; the side button cancels the edit.
- **Not changed:** Page Up/Down still don't repeat when held.

### M54. Round 44: the RetroArch cores screen — Decided (2026-11-28)
Your notes after using it.
- **A Search box** matches part of a core's name or its file name (`snes9x`), as you type, and
  combines with the System filter.
- **System is a dropdown** (your call, over a text search): Select or a click opens the list of
  systems over the form; Up/Down, Page Up/Down, Left/Right and letter jump move; Select or a click
  picks; Back or a click outside closes it unchanged. Left/Right on the closed field still step.
  It's a general option, `picker="yes"` on any `<choice>`, so other long choices (Genre, a
  system's Launcher) can use it later. Its panel is opaque (`pickerBackgroundColor`,
  `pickerBackgroundAlpha`) because Aeon Nox's form background is transparent.
- **Page Up/Down page inside a results list**; Page Down reaches the button bar only from the
  list's last row, and Page Up from the first row goes above the list. Elsewhere Page Down still
  jumps straight to the bar (M23), so Save stays one press away on settings forms.
  Cost: on a long list, the bar takes several presses (or Down past the last row).

### M53. Round 43: the mouse in Manage — Decided (2026-11-28)
Your request ("we badly need mouse support") and your design calls.
- **Left click** on a row focuses it and acts as Select; on a bar button it presses it, and a
  second click confirms one that asks first. A disabled row only takes focus, to show why.
- **The wheel** moves focus a row per notch, like Up/Down.
- **Hovering changes nothing**, so a stray mouse on a cabinet can't move focus.
- **Right click does nothing:** kept free for context menus later (your call), not Back.
- **Going back with a mouse:** a "< Back" button at the left of the title row ("< Close" on the
  first screen, where Back closes Manage), your request; also the mouse's side back button and a
  click on "Back: return" in the hints. The button is for the mouse and touch only: keys and
  controllers never focus it. Layouts can hide it (`backButton="no"`) or change it (`backText`,
  `closeText`, `backColor`). The ImGui screens get Back/Close buttons too.
- **"<" rather than "‹":** layout fonts are drawn from an ASCII-only glyph atlas, so "‹" vanished.
- **CI clicks for real:** the screenshot driver gained `click X Y`; the first-start script goes
  back from Add a system by clicking "< Back", and checks the screen changed.
- **Not tested by a click yet:** the wheel, touch, the side button, and a click on a bar button.

### M52. Round 42: confirmations wrap; progress bars — Decided (2026-11-28)
Your notes from the first real download (RetroArch, Aeon Nox).
- **A confirmation question has no "!"** and wraps above the button bar instead of ending in "...".
  The "!" stays on error and warning messages, where it marks them without relying on color.
- **A progress bar** (`<progress bind="..."/>`, a new field type) under the progress text on the download
  screens and Add games: filled by bytes while downloading and unpacking, by files while Add games copies,
  and sliding where there's no total (an AppImage or disk image installing, creating the launcher, scanning).
  Layouts style it with `progressColor`, `progressAlpha`, `progressBackgroundColor`,
  `progressBackgroundAlpha` and `progressHeight`; Aeon Nox uses the defaults (its focus color on a faint track).
- **Not changed:** the window title "RetroFE 0" is the monitor number, from upstream, telling windows apart
  on several monitors. Focus lost by clicking another window wasn't reproduced; SDL already releases held keys.
- **Next (round 43): the mouse in layout-drawn screens.** Click a row to focus it and select it, click bar
  buttons and Yes, wheel scrolls; hovering changes nothing (a stray mouse on a cabinet can't move focus);
  right-click is left free for context menus later, not Back (your call).

### M51. Rounds 40–41: staging the large install over the PC's drive — Decided (2026-11-28)
When the share came back, the large fixture's names were checked against it (only TurboGrafx-16
was wrong: the share calls it NEC TurboGrafx-16) and it came to about 108 GB, 84 GB of it
MSU-1 audio beside the SNES games.
- **Staged as it is**, not trimmed: the drive has 1.9 TB free, and a real SNES folder with
  MSU-1 tracks and saves tests that Add games copies only games. No script change needed.
- **Files go to the mounted drive by a kernel copy (round 41).** Writing to the drive over CIFS
  failed with EAGAIN at fsync (or at close without one). Round 40 took it for a passing lock and
  copied the file again; but for large files Python's read/write copy failed every time, and the
  PC kept only 524 MB of a 573 MB file. `cp` and `shutil.copyfile` (sendfile or copy_file_range)
  gave the right bytes, checked by SHA-256 read back over SMB, at 36 MB/s with no errors. So a
  mounted drive is now written with `shutil.copyfile`; SMB keeps its own writes.
- **Round 40's retries stay** as a safety net: the whole file is copied again on EAGAIN, EBUSY or a
  size mismatch, up to 20 times, 15 seconds apart. Other errors still stop the run.
- **A size check isn't proof.** Checking every staged file's SHA-256 against the share, read back
  over SMB, found 5 of the 15,858 files written by the read/write copy at the right size with the
  wrong bytes (3 MAME files, 2 MSU-1 tracks); they were copied again. All 30,291 files written by
  the kernel copy matched. The large fixture on the drive is now checked byte for byte
  (2026-11-28); if it's ever staged with an older script, check it the same way.

### M50. Round 39: emulator downloads on Linux and macOS — Decided (2026-11-27)
Your request. What each emulator publishes was checked on 2026-11-27.
- **Offered where there's an official build in a form RetroFE can install:**
  AppImages (Linux), zips of `.app` bundles (macOS), libretro's 7z (Linux) and
  DMG (macOS). Not offered: MAME off Windows (no official builds), PCSX2 on
  macOS (tar.xz), anything on Linux arm64 but DuckStation and PPSSPP.
- **DuckStation's Linux builds exist only on its rolling "latest" release**,
  so there its version is the release date (two builds on one day count as
  one).
- **Safety rules unchanged, extended:** an AppImage must be an ELF program;
  stored permissions keep at most rwxr-xr-x (never setuid); a link in an
  archive is recreated only if it stays inside the emulator's folder when
  followed as the system follows it, nothing is written through one, and
  removal deletes the link, never its target. The DMG is attached read-only
  with Apple's `hdiutil` (no shell, a time limit), only the `.app` is
  copied out and the image is always detached; nothing from it is run.
- **HTTP is libcurl outside Windows** (https only, redirects to https only).
- **Found on macOS CI:** libc++'s `std::filesystem::path` iterator is an
  input iterator, so `std::prev(end())` didn't step back and the "folders
  above the file" check also checked the file; the check now splits the path
  itself.
- **Codex quit early** (it delivered the first tables); Claude Opus 5.5 did
  the rest, tested on the worker (Linux) and CI (all four).
- **Not checked yet:** any real download off Windows, `hdiutil`, and every
  Linux and macOS launcher's arguments and portable mode (Windows' arguments
  are reused; the design doc marks each row unverified). A drive used on both
  Windows and Linux shares what's installed per emulator.
- **Adversarial review before merging (Claude Fable 5.1, your yes), checked
  before fixing:** critical, an archive's own links could carry a file
  outside the emulator's folder during unpacking (a `./link/...` name passed
  the name check, and the physical link check ran only after unpacking).
  Now every folder is made one part at a time with each part checked with
  lstat, "." and empty parts are refused, and each link is checked when it's
  made. Also: explicit modes (0755/0644) instead of the umask; Windows backs
  up a user's linked file by content again; a leftover disk image mount is
  detached; a rolling build replaced on the server is re-read once; curl's
  status from curl itself and SIGPIPE ignored; the write-through check at
  install now tested. Accepted (design doc "Limits"): link-to-folder changes
  in an update fail safe; a core from another OS on a shared drive is left
  on removal; Stop isn't seen during `hdiutil attach`.

### M49. Round 36: Linux and macOS back on every push — Decided (2026-11-27)
- **Linux x86_64 and arm64 passed at once** after weeks of Windows-only work
  (the worker builds with GCC on Linux every round).
- **macOS needed three things:** GitHub retired the `macos-14` runner (now
  `macos-15`, also for the by-hand app-bundle workflow); Homebrew's
  SDL2_mixer pkg-config file can't resolve without keg-only readline, which
  left every Mix_ function unlinked (CI adds readline's pkg-config folder;
  CMake finds the library itself when pkg-config gives none); and errors
  are now annotations, readable without a login.
- **Noticed:** Homebrew's `sdl2` is `sdl2-compat` (SDL2 on SDL3), so macOS
  builds against a different SDL than Windows and Linux; it builds and its
  tests pass, nothing more is known.
- **Still Windows-only in what users get:** emulator downloads (WinHTTP and
  the six Windows builds), the screenshot checks and the published test
  build. Each is a later choice.

### M48. Round 38: the larger test install — Decided (2026-11-27)
Your go-ahead (M30 had it "after Starter has been tried").
- **Ten cartridge systems, full lists, no videos:** MAME, NES, SNES, Genesis,
  Master System, Atari 2600, Game Boy, Game Boy Color, Game Boy Advance,
  TurboGrafx-16. Disc systems and videos would make it tens of GB.
- **Staged like a RetroFE root** (`collections\<System>\roms`, with
  `meta\hyperlist` beside), so Add games copies artwork and titles from it
  as it would from a real install.
- **Set up through Manage, downloads included** (RetroArch and eight cores),
  so the install also tries round 33's downloads.
- **Not checked yet:** seven of the ten folder names (only NES, Genesis and
  MAME are known); the share was offline. `--dry-run` checks them first.

### M47. Round 37: Add a launcher opens on Name — Decided (2026-11-27)
- **Your choice:** focus starts on Name, with Download an emulator visible
  just above, so someone with their own emulator types straight away and a
  newcomer sees the download one row up. (Round 33, M44, had focus on the
  link.)
- **A general `focus` attribute on `<form>`**, applied only when a form is
  opened fresh; a remembered focus (Back, after a reload) wins, and a hidden
  field falls back to the first row.
- **The ImGui renderer now remembers focus across screens** too, which it
  needed for the same Back behaviour.

### M46. Round 35: GitHub's limit — Decided (2026-11-27)
GitHub allows 60 unauthenticated API requests an hour per address and a
check of the six emulators costs six. Options weighed: (1) reuse results
longer; (2) check one emulator at a time; (3) an optional GitHub token;
(4) a version list published daily by the fork's own CI.
- **Chosen now (your choice): (1).** Opening the screen reuses a check up to
  an hour old; Check again asks unless the last check is under a minute old;
  an install uses the version the screen showed. Emulators release every few
  weeks, so an hour's delay costs nothing. The screen shows when versions
  were checked.
- **Kept for later: (4),** when releases are published: one request per
  check and no limit, at the cost of the fork running a daily job and users
  trusting it to pass on GitHub's checksums (download addresses stay pinned).
- **Not done:** (2) loses the list's "update available"; (3) stores a secret
  on the cabinet for a problem few will meet; reading GitHub's web pages
  instead of the API gives no checksums.

### M45. Round 34: review of round 33 — Decided (2026-11-27)
An adversarial review (Claude Fable 5.1, your yes) of round 33 found no
critical defect; each finding was checked before fixing.
- **Fixed:** paths from RetroFE's folder are the ANSI code page, not UTF-8
  (only archive entry names and manifest-relative names are UTF-8); no
  exception leaves the worker thread; a failed install discards its
  download; stopping doesn't join on the screen's thread (only quitting
  does); the cores list starts once a running job ends; a 403 is the rate
  limit only when GitHub says so; a removed emulator's leftover record owns
  its folder only while the folder holds just what was left; RetroArch's
  size comes from the response when libretro gives none.
- **Corrected:** a 304 isn't free for unauthenticated requests, so a check
  costs six of the 60 an hour.
- **Checked and fine:** RetroArch 1.22.2's 7-Zip unpacks to 517 MB, under the
  1 GiB per-block limit (it can take that much memory while unpacking).
- **Left as they are:** a crash between writing the new install record and
  clearing staging can leave files the new version dropped; stopping a
  download from the Settings key stops it even if Manage then stays open;
  an edited install record under `manage/` can name a "RetroArch ..."
  launcher for Remove to delete (needs local access, which allows anything
  anyway); redirects from libretro's server are followed, as a browser does.

### M44. Round 33: emulator downloads without the Catalog — Decided (2026-11-27)
Your request: emulator downloads back, without the Catalog or self-update.
- **The old code came back, trimmed** (from tag `catalog-last`): archives
  (zip, 7-Zip and self-extracting 7-Zip, never run), SHA-256 and CRC-32,
  GitHub releases with their cache and rate limit, the six-emulator list,
  cores, and the installer (staging, recovery, backups, what was
  installed), now `RetroFE/Source/Downloads`. Sources, package indexes,
  other package kinds and self-update stay removed. C2's rules hold:
  programs only from the built-in list and only into its own
  `emulators/<folder>/`; a core writes only its DLL; GitHub's SHA-256
  required; only libretro may lack one; a folder RetroFE didn't install is
  never overwritten.
- **Trust is a confirmation each time, not a stored setting** (C2 had "I
  trust these downloads" turning on a source): Install and Update ask
  "Download <emulator> from <where>?" every time, so nothing is stored and
  there is no setting to find later. Buttons' `confirm=` text can now read
  the model (`{bind:key}`) for this.
- **`manage/downloads/`** holds the cache, unfinished downloads, staging,
  `installed/<id>.json` and backups, since `catalog/` went with the
  Catalog.
- **Releases are read only when the download screen opens** (and Check
  again), never at start, as round 18 decided. Leaving an emulator's screen
  stops its download, as leaving Add games stops a copy.
- **Add a launcher opens on Download an emulator,** its first row, so a
  bare install reaches downloads in two presses from the hub.
- **Codex quit early on both jobs** (1-2 minutes, no changes); Claude Opus
  5.5 implemented them in the round's worktree, tested on the worker.
- **Not checked yet:** a real download. CI has no network tests; the first
  real install, the emulators' launcher arguments and portable files are
  checked on your PC.

### M43. Round 32: first-setup script is strict — Decided (2026-11-27)
- **`# soft-fail` removed from `setup-first-setup.txt`** as M38 planned,
  after it passed every CI run from round 27 to round 31. The marker and its
  handling in `build.yml` stay for future scripts.
- **Its first strict run failed, on a real race:** choosing From in Add
  games starts a count, during which every row was disabled
  (`importRunning`); a frame built then moved focus to the bar (Copy games),
  otherwise it stayed on From. The script had been tuned to the first case.
- **Rows lock only while copying** (`importCopying`), so focus stays on From
  (the rule in MANAGER.md: after an action focus stays where it was), and
  the artwork and titles toggles aren't refused during a count. Rejected:
  moving focus to Copy games after every pick, which would also make a
  mistaken pick one press from copying. The script uses Page Down, as the
  hint says.
- **Open:** on CI the screenshot taken 1 s after Page Down still showed From
  focused, though the following Return copied (so the jump had happened).
  Whether a frame lags on the runner or in RetroFE isn't known yet; the
  copy is what the script checks.

### M42. Round 31: review of rounds 25-30 — Decided (2026-11-27)
An adversarial review (Claude Fable 5.1) of rounds 25-30 found four bugs, all
in Add games; each was checked before fixing.
- **Titles and years read the wrong setting** (`list.metadataType`; RetroFE's
  is `metadata.type`). The brief named the wrong key and the test copied it.
- **Free space is checked per volume, with only what goes there.** It used to
  compare every artwork destination with the whole job, games included.
- **A name Windows can't narrow no longer stops Add games:** such artwork or
  metadata files are skipped and counted. Game files keep today's rule: RetroFE
  can't open them either (names are narrow strings throughout).
- **Titles' "already there" and "kept" are decided per file name;** a type
  RetroFE can't match with a file (a dot or slash in it) hides the switch.
- **`metaLock` keeps skipping the scan of `meta/`, but no longer blocks a
  re-import Manage asks for.** Before, neither Add games' titles nor Manage's
  existing re-import marker ever took effect with `metaLock=true`, which the
  packaged settings use. RetroFE also re-imported every start once anything in
  `meta/` was newer than `retrofe.exe`; now a newer `retrofe.exe` re-imports
  once (`MetadataRefresh::needed`).
- **One artwork or titles file failing no longer ends the job;** it's noted and
  the rest continue.
- **Fonts follow the larger axis scale** (round 28 used the smaller), so a
  stretched window (mirror mode, 16:9 in 5:4) never magnifies text; and glyphs
  sit at least 2 px apart, so small fonts don't bleed.
- **`# soft-fail` is read from the first line only, and covers only ordinary
  step failures:** a crash, or an install or startup failure, fails the build.
- Left as they are: the file-browser focus test can't reach FormWidget without
  a window (the fix read correct); artwork matching for emuarc systems.

### M41. Round 30 choices — Decided (2026-11-26)
- **Tests use the product's code, not copies.** The first-setup test had its
  own copy of how RetroFE loads its configuration, and it had drifted: no
  `settings1-15.conf`, `settings_saved.conf`, numbered collection settings or
  base layout path. Loading is now one function that RetroFE and the test
  share (`ConfigurationLoader::load`), and so is the step that turns a list
  entry into a game to start (`LaunchCommand::gameFor`).
- **Starting the process stays separate in the test.** RetroFE's start keeps
  handles for window and attract-mode handling and uses different Windows
  flags; sharing a core risked changing how games start. The test's comment
  says what it covers; the real start is covered by the screenshot scripts,
  which start games in the real RetroFE.
- **The test never starts RetroFE's log.** The built-in settings have a log
  line, which would send the test's output to the install's log.txt.
- **The SMB path is tested with a stand-in.** The test-drive scripts run over
  a fake smbclient on a temporary folder, and the result must equal the
  mounted-folder run. One real run against the PC is still owed.

### M40. Round 29 choices — Decided (2026-11-26)
- **No game database is shipped.** Titles and years come from the
  `meta/hyperlist` files of the install the games come from (OneSauce's copy
  has one per system), so Add games brings that system's file along, as it
  brings artwork (M36). A shipped database would raise licensing questions,
  and RetroArch's lists name games differently from the artwork.
- **Two places are looked in, no wider search:** beside the games
  (`<root>/collections/<System>/roms` with `<root>/meta`), and OneSauce's split
  layout, games in `content/retrofe` and metadata in `appdata/retrofe`.
- **The whole file is copied, renamed for the destination system's metadata
  type.** Entries for games not copied are harmless and serve later imports.
  A different file of that type already there is kept and the new one skipped:
  never merged, since the user may have their own.
- **Copied files get the current time.** RetroFE re-imports metadata only when
  `meta/` is newer than `meta.db`; a copy keeping the source's date could be
  ignored.
- **Types compare case-sensitively,** as RetroFE's own metadata lookup does.

### M39. Round 28 choices — Decided (2026-11-26)
- **Measured before fixing:** the same Home screen on CI at 1920, 1280 and
  960 wide showed clean text at the first two and missing strokes only at
  half size, where shrinking a glyph picture by two samples every other
  pixel. So it's a small-screen problem, not a bug at full size.
- **The fix is the font's size, not the drawing:** fonts are drawn at the
  size they appear when the window is smaller than the theme (never larger
  than the theme asks, never below 8 px). Text keeps its size and place;
  letter spacing can shift by a pixel where the font's hinting differs.
- **The fonts follow the window size when the theme loads,** like the rest
  of the theme; a window resized later gets them when the theme reloads.

### M38. Round 27 choices — Decided (2026-11-26)
- **Screenshot scripts fail the build** once they have proven steady (M34
  said "after a few passing rounds"): bare and Starter passed about 15 runs
  in a row. The first-setup script passed only its last two runs and
  depends most on timing, so it carries `# soft-fail` until it has passed
  a few rounds too; then the line is removed.
- **The policy lives in each script**, not in the workflow, so a new script
  starts strict unless it says otherwise.
- **Checked on CI** with a deliberate failure in the soft script: the build
  passed with a warning naming it.

### M37. Round 26 choices — Decided (2026-11-26)
- **One system, one core in the real window** (NES with `fceumm`); the
  first-setup unit test still covers all three systems. Typing is kept to
  the launcher's name: the system takes the name and extensions its core's
  `.info` file suggests, so `dat` isn't added and Little Lancelot isn't
  copied (11 games, not 12).
- **The setup install is what exists before the first step:** the bare
  install, the stand-in RetroArch and the downloads, taken from the
  first-setup test's hand-over (now `root\` and `downloads\`).
- **Waits are for what can be seen** where possible (`wait-drawn` after
  Manage closes and RetroFE reloads, `wait-file` for the copy and the
  launch); fixed pauses only between key presses.
- **Found while tuning, fixed in the product:** the browser's focus jumping
  to `C:\` as its places list filled in. The script still presses Left
  twice there, which is harmless now.

### M36. Round 25 choices — Decided (2026-11-26)
- **Artwork is looked for beside the games folder** (`../medium_artwork`,
  `../system_artwork`), the layout of a RetroFE or OneSauce system, so a
  copy of OneSauce needs no extra choice. Other layouts (EmulationStation,
  LaunchBox) aren't read.
- **Only the artwork of the games being added** is copied, matched by file
  name; artwork for other games (Metroid without its game) stays behind and
  is counted. Art named by title or by a parent game needs a game database
  (item 2 of the to-do list).
- **Artwork problems don't stop the games:** an unreadable artwork folder is
  reported and the games are still copied.

### M35. Round 24 choices — Decided (2026-11-25)
- **An outside review after a chain of rounds** (rounds 22–23, Claude
  Fable 5.1, given the commits and goals only). Its seven findings were each
  checked against the code before fixing; all held.
- **Windows: a start without a process handle counts as started.** RetroFE
  can't know how such a program ended, so it doesn't claim a failure; the
  reason stays in `log.txt`.
- **A completed build isn't published after `cancel()`.** Only the destructor
  and `cancel()` call it, so nothing is waiting for that snapshot.
- **The notice is checked by comparing pixels** of the bottom of the screen
  before and after the failed start (the clock at the top is left out). On
  CI every changed pixel lies inside the notice, so without it the check
  fails.

### M15. Linux build packages were installed in WSL — Decided
- To compile and test on Linux locally, the packages the Linux CI workflow
  uses were installed in your WSL Ubuntu (`apt-get install`, via passwordless
  sudo): SDL2 and its image/mixer/ttf libraries, GStreamer and plugins,
  minizip, webp, libusb, libevdev. Nothing else was changed there. Remove them
  with `apt-get remove` if you don't want them.

## Catalog

### C1. This fork from GitHub — Decided (publishing Deferred)
- Neither the fork nor upstream publishes GitHub releases; CI only uploads
  build artifacts, which need a GitHub login to download.
- Chosen: a `github` source type reading a repository's releases, a one-step
  "Add RetroFE from GitHub" on the Sources screen, an `app` package kind that
  updates RetroFE itself (only from GitHub sources), and a release workflow
  that runs when a version tag is pushed.
- **Deferred (your answer, 2026-10-24):** a release will come eventually,
  but nothing is published at this early stage. Creating it (pushing a tag)
  stays with you.

### C2. Emulator downloads — Decided (2026-10-29)
- **A built-in list of six emulators** (RetroArch, MAME, DuckStation,
  PCSX2, PPSSPP, Flycast) behind one `emulators` source the user turns on
  with "I trust these downloads" [a GitHub source per emulator added by
  hand: a bare repository doesn't say which file is the program, its
  arguments or how to make it portable]. Design:
  [design/emulator-downloads.md](design/emulator-downloads.md).
- **Programs are installed only from that source**, only into
  `emulators/<name>/`, decided from `sources.conf`, never from what a
  package or download says. Every other source still can't install
  programs. `emulator-` and `core-` ids are reserved for it.
- **7-Zip is read** with the LZMA SDK's decoder (public domain), because
  RetroArch, PCSX2 and MAME only publish 7-Zip (MAME as a self-extracting
  `.exe`, opened as an archive, never run) [ZIP only]. Only emulator
  packages, or files marked `"extract": true`, are unpacked; other `.7z`
  files are installed whole.
- **Checksums:** GitHub downloads must have GitHub's SHA-256; RetroArch's
  download from libretro has none, which its screen says; RetroArch cores
  are checked against libretro's CRC list (of the DLL inside each zip).
- **Cores come from libretro's nightly builds**, one zip each, offered only
  once RetroArch is installed; each makes a "RetroArch <core>" launcher.
  Nightly updates show only on the Cores screen, not as Catalog updates,
  and RetroArch can't be removed while cores are installed.
- **Each install makes its launcher** (`%RETROFE_PATH%` paths), unless one
  of that name exists. Removal keeps a launcher that was changed or that a
  system uses, and says which systems.
- **Updates replace every file the emulator shipped**, backing up the ones
  that changed (emulators update themselves; mixed versions break). Files
  the emulator wrote (settings, saves, BIOS) are never touched.

## Working method

### W1. Parallel agents work in git worktrees — Decided
- Each agent works on its own branch in a separate worktree, builds and tests
  there, and commits. Branches are merged into `feature/management-ui` after a
  Fable adversarial review and fixes. Nothing is merged to `master`.
- GUI testing happens in private test roots under `E:\Storage\Agents\<name>\`
  so agents don't disturb `E:\Storage\OneSauce` or each other.

### W2. The fork's changelog is separate from upstream's — Decided
- Upstream's `CHANGELOG.md` is left alone so upstream merges stay clean. The
  fork's rounds are summarized in [FORK-CHANGELOG.md](FORK-CHANGELOG.md).

### W4. Windows first — Decided (your direction, 2026-10-24)
- The design is still being iterated on, so development focuses on Windows;
  other platforms get tested much later.
- What changes: agents build, test and check on Windows only (no WSL runs).
  CI runs Windows on every push; the Linux and macOS jobs run only for
  `master`, pull requests to it, and by hand. Code stays portable as
  before (the existing platform splits are kept), but a Linux or macOS
  failure doesn't hold up a round.
- **Ended in round 36 (your go-ahead, 2026-11-27):** Linux and macOS run on
  every push again and a failure holds up a round like Windows (M49).

### W5. Agents without the Windows desktop — Decided (2026-10-28)
- From round 12 the orchestrating session runs on the Unraid server, not
  on your Windows machine. Implementation, fixes and tests are done by the
  isolated Codex worker (`/mnt/dev/agent-harness`), reviews by Fable
  agents, and every patch is read before it's committed.
- **Windows CI is the build and test of record.** Branches are pushed as
  `ci/<name>` to run it; the job repeats build errors, failing checks and
  the check count as annotations, which can be read without a GitHub login.
  The worker's image has RetroFE's Linux packages (rebuilt 2026-10-28), so
  it configures, builds and runs the tests with CMake on Linux before
  Windows CI runs.
- **Test builds go straight to a test drive on the PC** (your request,
  2026-11-02). Each passing Windows run on `feature/management-ui`
  publishes the `management-ui-latest` pre-release (the exe and Aeon Nox,
  without DLLs; docs/CI.md). An agent deploys it with
  `Scripts/test-build/deploy_test_build.py` to `\\JOHN-DESKTOP\retrofe`,
  using a share-only local account [Guest, which Windows disables and would
  open the share to the network]: every build is kept in `builds\`, and the
  test install `RetroFE-Bare` (its own RetroFE root) always has the newest
  `retrofe\retrofe.exe`, so a shortcut to it never changes [you running
  Install-TestBuild.ps1 against E:\Storage\OneSauce]. A OnesaUCE-derived
  install can sit beside it (Scripts/test-build/README.md).
- What needs your desktop (GUI checks, screenshots at 16:9 and 4:3)
  is listed in VERIFY.md instead.

### W3. CI: two macOS builds, Xcode project left unused — Decided
- `build.yml` builds macOS with Homebrew's libraries (quick, like a
  developer's Mac); `build-macos.yml` builds the universal app bundle with
  the frameworks in `ThirdPartyMac`. Both through CMake [keeping the Xcode
  project, which had none of the fork's code].
- `RetroFE/xcode` is left in place but unused and stale (`docs/CI.md` says
  so); it can be deleted later.
- The GStreamer installer used on Windows CI and releases is pinned by
  version and SHA-256; bumping the version means bumping the hash.
- A newer push cancels a branch's running build, except on `master`.
- Not run yet: `release-windows.yml` (needs a tag, see C1) and
  `build-windows.yml` (GitHub won't start a workflow the fork has never run
  by hand); both use the same install script as the Windows job that passed.

---

## Library (Manage data layer)

The full reasoning, with the options considered for each, is in
[design/manage-library.md](design/manage-library.md#decisions).

### LB1. One conf editor; SettingsFile is built on it — Decided
- `Library::ConfFile` (one file) and `ConfLayers` (later files win) replace
  SettingsFile's own code. Edits keep every untouched byte, including each
  line's own ending.

### LB2. Originals are kept in `<root>/manage/backups/` — Decided
- Before a file's first change, it's copied there at the same relative path;
  a file that didn't exist gets an `.absent` marker. RetroFE never reads
  `manage/`.
- A file that differs from the kept original is never deleted or overwritten:
  it's kept beside it first as `<name> (2).<ext>` and so on.

### LB3. Metadata edits go in `<root>/manage/metadata/<type>.xml` — Decided
- The file is hyperlist format and holds only the changed fields.
  `MetadataDatabase` applies it after importing `meta/`, so edits survive
  content updates and re-imports. Edits are also written into meta.db at once.
- Not inside `meta/`, because a change there makes RetroFE re-import on every
  start, due to its exe-time check.
- Clearing an edit restores the value RetroFE's import would give, read from
  hyperlist, mamelist and emuarc. A row that only the user's edits created is
  deleted. If a shipped file can't be read, meta.db is left alone and a
  re-import is requested.

### LB4. `media.basePath` (OneSauce) is honoured — Decided
- The order is `media.<type>`, then `media.basePath`, then `baseMediaPath`.
  The rule is applied in `Configuration` and in the library, so OneSauce game
  art shows.

### LB5–LB10 — Decided
- **LB5.** Menu-folder menus get `menu/<child>.txt`, and `menu_supported.txt`
  is kept in step.
- **LB6.** An empty `.sub` means every game: adding to it is a no-op, removing
  from it is refused, and removing the last entry deletes the file.
- **LB7.** A launcher override naming the default is removed.
- **LB8.** Media lookups check files rather than list folders.
- **LB9.** New systems are listed in `firstCollection` (read from RetroFE's live
  configuration) only when it's a menu or can become one. Otherwise they go in
  "Main", so a games collection never gets a menu.txt.
- **LB10.** The index is an immutable snapshot, rebuilt in the background. A
  change never cancels a running build: its result is discarded and another
  follows; only a build uninterrupted by changes publishes. (Revised in round 23:
  it used to publish the interrupted build, which could have missed the change, so
  a just-deleted launcher came back in Manage's list for a moment. Only a change
  discards a running build; a plain rebuild publishes it and then scans again.
  Edits arriving faster than scans can delay the snapshot. Current Manage changes
  are individual user actions, and imports notify once at the end.)

### LB11. `launcher = a, b, c` uses `a` (fork compat) — Decided
- OneSauce/RetroFE Plus data names a default and its alternatives; 25
  collections on K: do this.
- RetroFE (`CollectionInfoBuilder`, `Launcher`) and the library use the first
  name. The library shows the rest as read-only alternatives.
- Setting the launcher in Manage moves the pick to the front and keeps the rest.
- Options considered: leave the lists unresolved, or rewrite each list to a
  single name. Both were rejected: the first stops OneSauce games launching,
  and the second loses the alternatives.

### LB12. `list.includeFile` / `list.excludeFile` are honoured (fork compat) — Decided
- When set, they replace `include.txt` and `exclude.txt` as the collection's
  lists, with the same format and rules. Paths are resolved like other keys:
  `%BASE_ITEM_PATH%`, `%ITEM_COLLECTION_NAME%`, and relative to the root.
- Applied in RetroFE's `ImportDirectory` and in the library scanner.
- Option considered: keep ignoring them. Rejected, because then stock RetroFE
  would list games OneSauce hides.
