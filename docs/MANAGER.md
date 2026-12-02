# Home Menu, Settings and Manage

RetroFE can start with nothing but its executable. With no `settings.conf`,
`controls.conf`, collections or layout it uses built-in defaults, and you set
everything else up from inside RetroFE: add a launcher (the emulator program
you installed yourself), then a system and its games, all in Manage.

## The Home menu

With `homeMenu = yes` RetroFE starts on **Home**:

| Item     | What it does |
|----------|--------------|
| Settings | Display, menu and video settings, and [Controls](#controls) |
| Manage   | Games, menus, systems, videos, launchers and themes |
| Browse   | Opens `firstCollection`, your usual top menu. Back returns to Home. |

`homeMenu` is on for a bare install and in the `settings.conf` the setup
creates. Existing installs don't have it, so they start on `firstCollection`
as before. Kiosk mode always skips Home.

Home keeps that order, but starts on **Browse** once there's something to
browse (any collection), and on **Manage** on a bare install, where Manage
opens anyway to add the first system. That holds after every reload too
(a saved change, closing Manage with changes waiting, Settings' Save).

F10 opens Settings from anywhere, switches to it from another screen, and
closes it again; change the key with `manager` in `controls.conf` (the first
keyboard key it lists), or in Settings > Controls (Open Settings). Back or
Escape returns to the screen you came from, where you left it, and closes the
first one. In kiosk mode the Settings key does nothing.

Home is a collection built into RetroFE, so a layout styles it like any other:
`layouts/<layout>/collections/Home/layout/layout.xml`, with artwork named after
the items (`Settings`, `Manage`, `Browse`).

## Settings and Manage screens

Each screen is a **form**: fields bound to settings or other values. Up and
Down move between fields; Left and Right change a switch, number or choice,
or page through a list of results; on note-only screens Up/Down scroll a row
and Left/Right scroll a page; RetroFE's **letterUp** and **letterDown**
controls jump through a list of results to the first row of the previous or
next letter; Select edits text, opens the
[file browser](#choosing-a-folder-or-a-file) on a folder or file field,
presses a button, or opens a link or a result (Right on a folder or file field
types the path instead). While editing text, type and press Enter to keep it
or Escape to cancel; Ctrl+V pastes; Left, Right, Home, End and Delete move and
delete in the text. In a multi-line field (a game's story), Enter starts a new
line and **Ctrl+Enter** keeps the text; Up, Down, Page Up and Page Down move
the cursor between lines too.

The screens use the same words throughout: **Save** writes what you changed;
**Undo changes** drops edits not saved yet; **Put back the original** restores
what a file was before Manage first changed it (from `manage/backups`); **Put
back the default** returns a setting to RetroFE's built-in default. Where a
screen writes is a **Saved in** row with the file or folder. A change RetroFE
has to load says "RetroFE reloads to show it": RetroFE reloads by itself a
moment after the save (see below) and Manage comes back where you were.

**Mouse:** The pointer appears when the mouse is moved or a button is pressed. On layout-drawn screens, mouse buttons mapped to RetroFE controls act as those controls, and double clicks are ignored; on ImGui screens the mouse belongs to ImGui as before. Left-click a row or pinned button to focus and select it; a disabled entry can be focused to show its reason. Click a confirmation button again to confirm. The wheel scrolls three rows per notch (or scrolls the open dropdown); focus follows only when it would leave view. The back button at the right end of the bar, the mouse's side button, or the Back hint returns; a click on an earlier screen in the title row's path goes back to it. An unmapped X1 button goes Back. Hovering and unmapped right or middle clicks do nothing. Touch taps work like left clicks. On-screen keyboard keys can be clicked or tapped; clicking or tapping outside the keyboard finishes typing.

**Settings** starts with **Controls** (see [Controls](#controls)), then
Display (Fullscreen; **Monitor**, which sets `screenNum0` with a numbered display
choice; **Screen size**: the screen's size, 1920 x 1080,
1280 x 720 and other common sizes, or Custom, which shows Width and Height;
Hide mouse; Capture mouse), Menus (**Theme**, which sets `layout`; Start on Home; Browse
opens) and Video, then Save. A size that isn't in the list shows as Custom.
Save reloads RetroFE. Hide mouse and Capture mouse apply then; fullscreen, monitor and
screen size apply the next time RetroFE starts (a reload keeps its window). Capture mouse (`captureMouse`, off by default) is enabled
only with fullscreen and keeps the pointer on RetroFE's screen if it is already there.
In a window the pointer always moves freely, and RetroFE never moves it at startup,
after a game or at exit. Hide mouse controls visibility without confining the pointer.
A missing configured main display falls back to display 0 with a warning. Windowed
RetroFE opens centred on the chosen monitor; automatic size uses its usable bounds.

### Choosing a folder or a file

Select on a folder or file field (a system's games folder, an emulator
program, a replacement logo or video...) opens RetroFE's own browser, a screen
like the others, driven by the controller:

- **The first screen lists places to start from**: where the field's value is
  now, the field's own suggestion (a game's or system's media slot suggests
  its media folder), RetroFE's folder, folders picked from before (since
  RetroFE started), your Downloads and Desktop, then every drive with its
  name and free space as they arrive from background workers (removable
  ones say so; a slow drive does not hold up the screen).
- A field with a value, or with a suggestion, **opens straight in that
  folder** (the media fields open in the slot's own folder, or the nearest
  folder that's there); Back from it shows the places.
- **Each folder is a screen**: `..` goes up a folder; folders end in `\` and
  say what they hold ("212 files matching zip" for a system's games folder,
  counted from the Extensions field; "3 folders", "Empty"), counted in a background batch for the first 50 folders. Counts stop at
  10,000 entries and show `+` when capped; unreadable folders say "Can't be read". A file field lists only the files
  its pattern allows, with their size and date, and **pictures as
  thumbnails** for files up to 8 MB; videos show their size and date.
- **Select on a folder opens it.** A folder field has **Use this folder** at
  the top; a file field takes the file Select is pressed on. Either way the
  field gets it as if it were typed (nothing is saved until the screen's own
  Save, Add or Use this file), and "Chose ..." says what it got.
- **Back goes back up** the way you came, and from the places it cancels,
  leaving the field as it was.
- **Left and Right jump to the next or previous first letter**, as do the
  letter up / letter down controls when they're mapped. A folder with more
  than 200 entries shows the first 200 and a **Search** field (part of the
  name) for the rest.
- Paths are shown and given back **the way the field keeps them**: a
  launcher's program written relative to RetroFE's folder (or with
  `%RETROFE_PATH%`) stays that way when the new one is inside RetroFE's
  folder too; everything else gets the full path, as Windows' dialog gave.
- **Browse with Windows...**, the system's own file dialog, is offered at the
  bottom after a mouse button press while Manage is open, with mouse use
  in the last 15 seconds. Touch and motion within a second of RetroFE moving
  the pointer do not count. Closing Manage resets this. A trackball or light
  gun button reported as a mouse button can also qualify; motion alone cannot.

The browser is the form `file-browser` (bindings `browse:`), so a layout can
style it with `forms/file-browser/layout.xml`; Aeon Nox has one for 16:9 and
4:3 with taller rows for thumbnails. The theme editors' file chooser lists
folders the same way.

A screen's buttons (Save, Undo changes, Start this game...) sit in a **bar
pinned at the bottom**, always in view while the rows above scroll. **Page
Down** (the `pageDown` control: the keyboard's Page Down, or the right shoulder
button on a pad with RetroFE's built-in controls) jumps to the bar's first
button that can run now without asking to confirm, when there is one;
**Page Up** goes back to where you were. Inside a results list, Page Up/Down move a page; at the first row Page Up moves above the list, and at the last row Page Down jumps to the bar. A choice with a dropdown opens beside its field, below when there is room and otherwise above. Select opens it; Up/Down move, Page Up/Down or Left/Right page, letter controls jump letters, Select chooses and Back cancels. Down past the last row, or Up past the
first, also goes into the bar; Left/Right, or Up/Down, move along it, and Down past
its last button (the back button) goes round to the top. The hints say where
the jump goes ("Page down: Save"), in green once something you changed can be saved; without
a bar, Page Up and Page Down move a page. A button that can't run now is
dimmed, and says why while it's focused (in the hints, or the help panel).
Statuses that need a look are colored: amber for a warning ("Won't start",
"Missing", a launcher "which isn't installed"), red for something broken.

**Manage** links to a screen for each part of your setup: Games, Menus,
Systems, Videos, Launchers and Themes.

- On a bare install start with **Add your first launcher/emulator**, then
  **Add your first system**. Creating the launcher from the hub returns there
  and focuses the first system link. The launcher link disappears once any global, collection
  or local launcher exists. The welcome and system link disappear once a system exists.
- Saved changes that need a reload are applied automatically. Manage returns
  to the same screens, breadcrumb trail, searches and filters, and focus (a
  game's or launcher's row too, once the library is read again; not if you
  pressed something meanwhile), with what the save said ("Created the launcher
  NES.", as the success or note it was), what the screen finished ("Copied 12
  games..."), or "Applied 2 changes.". Screen titles in the trail are read again
  (a game renamed by the save).
- The reload comes once nothing has been pressed, moved, clicked or typed for
  1.5 seconds, so several quick changes (moving a menu entry five places) give
  one reload. It waits while anything would be lost or cut short: unsaved edits
  on any screen in the trail (a started Add a system, Add a launcher, New menu,
  New theme or Rename launcher, a file chosen for a media slot, a playlist name
  typed, a folder chosen on Add games and not yet copied), text being typed, a
  download, copy, key capture or library read, the theme or layout editor, an
  error message (until the next press or another screen), an open dropdown or a
  confirmation waiting for its second press. Then the title shows "2 changes
  waiting", and the reload follows by itself once that's over; closing Manage
  applies them too.

After an action, focus stays where it was. When the button you pressed goes
away (Hide this game, Install, Undo changes), it moves to the nearest other
row, but never onto a button that has just appeared (usually the undo of
what you pressed: Show this game again, Remove) or one that asks for
confirmation, when there's anything else. If that's all there is, Select
there waits until you've moved ("Any direction, then Select: ..."), so a
second press from someone still holding Select does nothing. After **Start
this game**, Manage comes back with focus on Start this game.

**Games** searches every installed game by name or title. The results come
straight after Search (up to 300; letterUp/letterDown jump through them by
letter); **Filters**, between the two, says what the search looks through
("All games", "Arcade, without metadata", "Hidden games in Arcade") and opens
the filters: one system or merged collection or everything under a menu,
only games without metadata, or only hidden games, with how many games
match. Choosing a game shows its facts and artwork (with how
often it was played, when last, and for how long, from
`collections/playCount.txt` and `timeSpent.txt`; RetroFE counts plays only
when `lastPlayedSkipCollection` is set, and only of programs that started,
while time played is always kept; a game with no plays says when they aren't
counted),
with a screen for each thing you can change:

- **Metadata**: title, year, manufacturer, developer, genre, players, rating,
  score and clone of. Genre, players and rating are choices of the values the
  system's games already have (numbers in order), with **None** then **Other...** first to type
  one it doesn't. Changes are saved in `manage/metadata/<type>.xml` (the
  **Saved in** row), so a content update doesn't undo them; each changed field
  has **Put back the original title** (year, genre...), which returns it to
  the shipped value.
- **Launcher**: another installed launcher for this game only, or the
  system's (which removes `collections/<system>/launchers/<game>.conf`, the
  **Saved in** file). When the game won't start, one line says why, and each
  launcher name it asks for that isn't defined gets an **Add a launcher called
  <name>** link, which opens Launchers' Add a launcher with the name filled in.
- **RetroArch** (only for a game whose launcher runs RetroArch): see
  [RetroArch settings](#retroarch-settings).
- **Media**: every kind of art, video and text in two lists, **Shown** (with
  thumbnails of pictures, and whether it's the game's own file or folder or a
  fallback from its title, its parent or the collection's default) and
  **Missing**. Replace one from a file (the slot's **Saved in** row says
  where), clear the game's own file (a fallback can't be cleared), or put back
  what it had before. A slot can also be a [folder of files](#media-folders).
- **Playlists and collections**: a **Favourite** switch (it adds or removes
  the favourite straight away and says so under it), add to or take out of a
  playlist, and show it in a merged collection or take it out (`<system>.sub`).
  When the game's pages have no playlist yet, **New playlist...** opens the
  system's Playlists screen to make one.
- **Description**: the story text (`medium_artwork/story/<game>.txt`, the
  **Saved in** row) in a multi-line field, or replaced from a file. Lines you
  didn't change keep their exact bytes and line endings; new lines get the
  file's own.
- **Saves**: the game's save files and save states, for games that start in
  RetroArch (other emulators keep saves their own way, so those say **Not
  known for this emulator**). It shows where RetroArch keeps them, worked out
  from `retroarch.cfg` as RetroArch does (`savefile_directory`,
  `savestate_directory`, saving beside the game, a folder per content folder
  and per core), and lists the game's files: exactly its name with a save or
  state ending (`.srm`, `.state`, `.state1`..., `.state.auto`, their `.png`
  pictures, `.rtc`...), never another game's (on Windows, where `Sonic.srm`
  and `sonic.srm` are one file, ignoring case), as one **This game's files**
  link ("7 files") so the backups come next. **Back up now** copies them to
  `manage/saves/<system>/<game>/<date-time>/` (the Backups' **Saved in**
  row); **Delete these saves** backs
  them up first, then deletes them. Each backup opens on its own screen with
  its files: **Restore this backup** backs up what's there now, then puts the
  backup's files back (so the game has exactly those), and **Delete this
  backup** removes it. When another system's game of the same name shares the
  files, the screen says so.

The game's screen also has:

- **Start this game**: closes Manage and starts the game the way its system's
  page does: its own launcher choice included, and last played (the system's
  `playlists/lastplayed.txt`), play count and time played kept as for any
  launch. When changes made in Manage are waiting, RetroFE reloads first, so
  the game starts with them. A missing program is pointed out
  before starting. If the launcher needs the game file and it cannot be found,
  the game does not start. When the game exits, Manage returns to the game with focus
  on **Start this game**, keeping the screens you came through, their focus,
  searches and filters, even when RetroFE reloaded first. Back shows your
  previous results. If a saved screen is no longer available (for example, a
  collection was renamed), it opens Manage > Games (that collection) > the
  game instead. It says why if the game couldn't start. With unsaved changes on an open screen,
  the first press says so and the second leaves them and starts the game.
  A game started from a Browse page that cannot start shows why at the bottom
  of the screen for a few seconds. Attract mode only logs the reason.
- **Hide this game**: adds it to its system's exclude list (`exclude.txt`,
  or the file `list.excludeFile` names), so RetroFE stops listing it. Hidden
  games are found with **Only hidden games** in Games' Filters. Their screen
  starts with **Hidden from RetroFE** and the list that names them, keeps the
  Metadata, Media and Description links (so a title or art can be fixed
  without showing the game first), and has **Show this game again**, which
  takes them out of the list. Launcher, Playlists, Saves and Start need the
  game listed.

Every change keeps the original in `manage/backups/` first, and RetroFE
reloads to show it.

#### Media folders

OneSauce keeps some art as a folder of interchangeable files where one file
would be: `system_artwork/video/` holding `ARCADES 1.mp4` to `ARCADES 9.mp4`
instead of a `video.mp4`. RetroFE shows one of them at random (removePlaylist,
B on OneSauce's controls, moves to the next; see
[ONESAUCE-COMPAT.md](ONESAUCE-COMPAT.md)). Every media screen (a game's Media,
a system's or video collection's Media, a menu's artwork) shows such a slot
as **a folder of N files (one shown at random)**, says where the folder is,
and lists its files. From there:

- **Add it to the folder** copies the file chosen in the file field into the
  folder under its own name (a name that's taken is refused).
- Choosing a file opens it, with **Take it out of the folder** and **Keep only
  this file**, which copies it beside the folder as the slot's one file
  (`video.mp4`) and empties the folder.
- **Clear the folder** takes all its files out. A folder left empty is
  removed; other files in it (a README) stay.
- **Put back the original** puts the folder's files back as they were before
  Manage changed them, and removes a file Manage put beside it.

Files taken out are kept in `manage/backups`. A file beside a folder wins
(as in RetroFE): the screen says so and marks the folder's files "not shown".
**Use this file** puts the new file beside the folder, where it wins, and
leaves the folder as it is; **Clear** removes only a single file, never a
folder (clearing a file that wins over a folder shows the folder again).
Folders count as art the slot has. Folders aren't used for text (a story),
or in a game's own ROM folder. Menus (the scrolling list) use folders too.
A game named `default` has the collection's `default/` folder as its own,
which every game without art of its own shows, so its screen says so and
**Clear the folder** and **Keep only this file** are refused there.

**Systems** and **Videos** are described [below](#systems-and-videos).
On a bare install Manage opens by itself and says where to start.

### Menus

**Manage → Menus** shows the menus you browse, starting with the one
**Browse** opens (`firstCollection`; "Change what Browse opens", marked **In
Settings**, goes there). Each row is indented under the menu that lists it and
says in a few words how many entries or games it has ("3 entries", "622 games",
"merged, 40 games"; the top row also says "Browse").
Entries that name no folder, are spelt differently from their folder (RetroFE
then finds the folder but not its settings) or lead back up (a loop) say so.
Menus and merged collections no menu reaches are listed below the tree.
Search shows matches with their path ("Main > Consoles > SNES").

Choosing one shows its details (folder, kind, the menus that list it, the
systems a merged collection shows, which theme page draws it) and links to:

- **Entries** (menus): the entries in order. Choose one to move it up or
  down, open it, remove it from the menu (the collection stays), or rewrite a
  wrongly-cased entry with the folder's spelling. Add any collection that isn't
  listed yet and wouldn't make a loop. Menus that are a `menu/` folder are
  sorted by name by RetroFE, so new entries go in name order and can't be
  moved. `menu_supported.txt` (RetroFE Plus) is kept in step when it's there
  (said on the menu's details, not on every screen).
- **Sources** (merged collections): one `.sub` file per system, with what it
  shows. Adding a system writes an empty `.sub`, which shows all its games;
  removing one keeps the file in the backups. To show only some of a system's
  games, take games out on each game's **Playlists and collections** screen
  in Games.
- **Info and artwork**: title, manufacturer, year and genre (`info.conf`,
  Save/Undo), and the collection's own artwork in `system_artwork` (logo,
  marquee, device, LED marquee, video, story and any others there): preview,
  replace from a file, clear, or put back the original. When the menu that
  lists it has its own art for the entry, that's what Browse shows, and the
  screen says so. Art kept as a [folder of files](#media-folders) is listed
  and changed file by file.
- **Actions**: a new menu or merged collection inside this one, and Delete.
  Only menus and merged collections that hold nothing but menus, sources,
  settings and artwork can be deleted, never the menu Browse opens. Their
  entries move up into the menus that listed them, in their place; a merged
  collection's games stay in their systems; every file goes to
  `manage/backups`.

**New menu or merged collection** (on Menus, or a menu's Actions) makes
`collections/<name>/` with `settings.conf`, `info.conf` and an empty
`menu.txt`, or a `.sub` showing all of one system's games, and lists it in the
menu you pick. Changes show in RetroFE once it has reloaded, which it does by itself.
Not here yet: changing several at once, playlists on menus, `cyclePlaylist`.

Settings writes each value to the file RetroFE actually reads it from:
`settings.conf`, `settings1.conf` to `settings15.conf`, or
`settings_saved.conf`. It only changes that line, keeping comments and
layout. Values set in an override file say so ("Set in settings1.conf").

### Systems and Videos

**Add games**, near the top of a system's screen, adds files you already own.
On a new install, the games hint for the one empty system opens it directly.
Up/Down and Select reach every field and button; Back returns to the system.

- **From** opens the folder browser. Its count uses the system's extensions,
  including their case, just like Browse. **Include subfolders** starts on;
  changing it counts again on a worker thread.
- **Copy artwork too** appears, on, when From has a `medium_artwork` or
  `system_artwork` folder beside it (a RetroFE or OneSauce collection's
  layout). Its note says how many of the games found have artwork and whether
  there is system art. After the games, each game's files and media folders
  in every artwork type are copied, then all of the system art. Artwork named
  after games that aren't being added stays behind and is counted. It goes
  where RetroFE reads this system's media: `collections.<system>.media.<type>`,
  then `media.basePath`, then `baseMediaPath`. An artwork folder that can't
  be read is reported and the games are still copied. Turn it off to copy
  games only.
- **Copy titles and years too** (on by default) appears when the From folder
  is a system's `roms` folder in another RetroFE install and that install has
  metadata for the system: `meta/hyperlist` or `meta/mamelist` files named for
  its metadata type. For OneSauce, whose games are in `content/retrofe` and
  whose metadata is in `appdata/retrofe`, both are looked in. The whole files
  are copied after the games and artwork, renamed for this system's metadata
  type (a suffix after the first dot is kept), and RetroFE imports them the
  when RetroFE reloads after the copy, whether or not `metaLock` is on. If this install already has a different file
  for that type, yours is kept and the new one is skipped.
- **Into** shows the games folder: `list.path` (the first folder if several),
  otherwise `<baseItemPath>/<system>`, otherwise `collections/<system>/roms`.
- **Copy games** makes that folder if needed and copies matching files without
  changing the originals. When `list.romHierarchy` is on (or RetroFE uses a ROM
  hierarchy for this system), it keeps subfolders. Otherwise it puts games in
  one folder, since Browse would not find games below it. Disc and playlist
  companions keep their paths relative to their `.cue`, `.gdi` or `.m3u` file;
  only references within that file's folder or below are copied. Missing
  references are reported. Files whose extensions are not in the system's list
  can still be copied as companions.
- An existing name with the same size is counted as already there. A different
  size is a conflict: the existing file stays and the new file is skipped.
  The result counts conflicts and missing references and names the first few.
  Free space is checked for the games, companions and artwork before any
  copying.
- Copying runs in the background with progress and **Stop**. Stop, Back or
  closing Manage stops the job, removes its partial file and keeps completed
  files. The result stays on the screen. The Library rescans after copies,
  including stopped jobs that finished some files; RetroFE reloads by itself
  afterwards, Browse shows the games, and Add games comes back with the result.
  A folder chosen but not yet copied counts as unsaved, so it isn't lost to a
  reload. The hub hint disappears once games are found.
- **Use this folder instead** asks for confirmation, copies nothing and saves
  `list.path` through the settings editor. The old settings are backed up in
  `manage/backups`; paths inside the root use `%RETROFE_PATH%` so the install
  can be moved. This does not change whether Browse reads subfolders.

**Systems** lists every collection with games of its own: search by name or
title, or pick a menu to see only the systems below it. Each row shows the
game count and the launcher. **Add a system** starts with a compact **Launcher**
choice: use Left/Right to choose any global launcher, including RetroArch core
launchers, or **A program on the drive...**. Coming back from adding launchers
elsewhere, the choice includes them and selects the new launcher when exactly
one was added. Without launchers, the choice shows only the program option and
a note explains that a system needs a launcher first.
Choosing a program shows Program and Arguments; paths inside the root are written
with `%RETROFE_PATH%` in the system's own `launcher.<os>.conf`.

A launcher whose program is a standalone emulator RetroFE knows by its file name
(`mame.exe`, `duckstation-qt-x64-ReleaseLTCG.exe`, `pcsx2-qt.exe`,
`PPSSPPWindows64.exe`, `flycast.exe`) suggests its system name and extensions. A
RetroArch launcher uses `systemname` and `supported_extensions` from
`<RetroArch's folder>/info/<core>_libretro.info` for the core it loads (`-L ...`),
when that file is there.
Suggestions can change with the launcher until you type in a field; typed values stay.
Other launchers have no suggestions. Then choose Name, List it in, Games folder and
Extensions. Games folder is optional: its status shows the default folder, made when
you add the system. It is `<baseItemPath>/<Name>` when `baseItemPath` is set, otherwise
`collections/<Name>/roms`. Only a different chosen folder writes `list.path`.
Choosing an existing folder still counts matching files and warns about extensions
that differ only in case. Videos keep their existing add form and require a folder.

With exactly one system and no games in it, the hub offers **Add games to
<system>**, opening Add games for that system.
The first-system link disappears once a system exists.

A system's screen shows the menus it's in, its games folder and extensions,
with a link to each part (Games shows its count; the Launcher link names the
launcher and carries the warning when there's none or it isn't installed):

- **Games** opens the Games screen for this system.
- **Settings**: extensions (tidied: no dots, no duplicates, case kept,
  because RetroFE compares it), sort by title, show missing games, and the
  metadata file. Folders are shown, never changed. Save writes only these
  keys, to the file each comes from, in that file's own style (`true`/`yes`).
- **Launcher**: the default launcher, from the installed ones. A system's own
  local launcher is offered as `<system>.<name>`, the name RetroFE looks it up
  by. A RetroFE Plus list (`launcher = a, b, c`) keeps its alternatives: the
  one you pick moves to the front. When the system has its own launcher file,
  the screen says that file decides.
- **RetroArch** (only when its default launcher runs RetroArch): the
  core-wide settings, core options and controls of that core; see
  [RetroArch settings](#retroarch-settings).
- **Info**: title, manufacturer, year and genre in `info.conf`; an emptied
  field is taken out. "This is a video collection" writes `type = videos`,
  which moves it to Videos.
- **Media**: the system's own art in `system_artwork` (logo, marquee,
  device, fanart, video, story and any other file there), each with a
  preview. Replace one from a file, clear it (only its own file, never art
  shown from elsewhere), or put back what it had before Manage changed it.
  A [folder of files](#media-folders) in `system_artwork` (OneSauce's
  `video/`) is a slot too, with its files listed.
- **Playlists**: create, rename and delete playlists, and add or take out
  games. `all`, `favorites` and `lastplayed` (any case) are RetroFE's own and
  are shown but not changed. RetroFE shows only playlists with games in them
  and, when `cyclePlaylist` is set, only the ones it names: a playlist screen
  says so and can add it to the system's `cyclePlaylist`. A playlist named
  like a sort field (`year`, `playCount`...) is sorted by it.
- **Check this system**: a one-line summary, then **Problems**, as
  sentences, for a system no menu lists, a games folder that isn't there, no
  files with its extensions (including ones that differ only in case),
  include and exclude lists that leave nothing, a missing or uninstalled
  launcher or its missing program, and no metadata; then **Notes**, which
  say how this fork reads a setting (a OneSauce key it honours, a launcher
  list) and aren't counted as problems. It never changes anything.
- **Delete this system**, under **Actions**, appears only for a system that is empty or was added
  here, isn't a menu or merged collection, isn't listed by a `menu.xml`, whose
  games folder isn't inside its own folder, and whose folder holds only
  settings, lists and art. It asks first, moves the whole folder to
  `manage/backups/deleted/<name> <time>`, then takes it out of its menus (if a
  menu can't be changed, everything is put back); its games aren't touched.

Settings, Launcher and Info each have a **Saved in** row naming the file they
write. Every change keeps the original file in `manage/backups` first and
takes effect when RetroFE reloads, which it does by itself after the save.

**Videos** is the same for **video collections**: systems whose files are
videos, marked with `type = videos` in their `info.conf`. They're listed
under Videos, not Systems, and each row says how its videos play.

- **Plays in RetroFE** (`play = here` in `info.conf`): selecting a video in
  Browse plays it full screen inside RetroFE. Select pauses and resumes,
  Left and Right go to the previous or next video, Up and Down seek, the skip
  keys jump a minute, and Back returns to the list on the video you were
  watching. When a video ends the next one starts; after the last one you're
  back on the list. A video that doesn't start within 10 seconds (a file the
  player can't open) is skipped. Each video that starts counts as played in
  last played and the play count, as a launched game does (RetroFE keeps those
  only when `lastPlayedSkipCollection` is set). Attract mode doesn't start
  these videos. Sound follows RetroFE's video settings (`MuteVideo`, and
  the layout's `volume`). RetroFE's player opens mp4, avi, mkv, mp3, wav and
  flac files.
- **Plays with an external player** (`play = launcher`, or no `play` line, as
  for video collections made before): its launcher starts, e.g. VLC or mpv.

**Add a video collection** starts with the extensions `mp4,mkv,avi` and
**Plays: In RetroFE**, which needs no player program (file types RetroFE
can't play are refused there). Choose **With an external player** to pick the
launcher `VideoPlayer` or, when there's none yet, the player program (VLC or
mpv get their usual full-screen arguments); Manage then writes
`launchers.<os>/VideoPlayer.conf`.

A video collection's **Playback** screen (its Launcher screen) switches
between the two. Switching to an external player needs an installed player;
switching to RetroFE keeps the launcher for later. Its **Check** says which
extensions RetroFE can't play when it plays them itself.

In Browse a video collection's page shows its list and the selected video
playing beside it: Aeon Nox draws it with `collections/_videos/layout`, and
the player with `player.xml` there (`player 4x3.xml` for 4:3), and RetroFE has
built-in pages when no layout is installed. A layout can give one collection
its own pages in `collections/<name>/layout/` (`layout.xml`, `player.xml`).

### Launchers

**Manage → Launchers** starts with **Add a launcher**, then lists every
launcher (the global ones in `launchers.<os>`, a system's own launcher file, a
system's local launchers) with where it's defined, its program (flagged when
missing) and how many systems and games use it, then the names systems or
games ask for that no launcher defines: listed there when there are up to
ten, else one **Used but not defined** link with their count (OneSauce asks
for over a hundred) to a screen listing them. Each opens Add a launcher with
the name filled in. **Add a launcher** asks for a name, the emulator, its
core (RetroArch), the arguments (the game's file, RetroArch with a core,
MAME, or your own), the working folder and whether RetroFE restarts
afterwards:

- **Emulator** reads "Not chosen yet" until one is chosen. Select opens
  [Download an emulator](#downloading-emulators) as a picker: an installed
  emulator is marked with Select and chosen with **Apply**; one that isn't
  installed opens its screen to **Install** it first, and back on the list
  it's marked, ready to Apply (only on the picker it was installed from: an
  install that finishes after you left marks nothing in a later one).
  Installing from here makes no launcher of its own (the one being added is
  the launcher; the screen's Launcher row says so), though it's recorded as
  installed like any other. **Add Custom Emulator**, at the top, opens the file
  browser for a program you have already, in the current program's folder; the
  file chosen is the emulator, and you're back on Add a launcher. A path typed
  there (Right) is chosen the same way. Page Down goes to **Apply**, green when
  it can run. Choosing fills the program and the arguments that fit it
  (RetroArch's `-L <core>`, MAME's, a downloaded emulator's own, else the
  game's file; a program file nothing is known about keeps the arguments
  chosen), and the row shows the emulator's name or the file's. Choosing
  another emulator drops a core that no longer applies.
- **Core**, below it, reads "N/A" and can't be chosen unless the arguments
  are RetroArch's; then "Not chosen yet" or the core's file. Select opens
  **RetroArch cores** as a picker the same way: installed cores are picked,
  others open to be installed first (no launcher of their own), and **Add
  Custom Core** chooses a core file (`*.dll`, `*.so`, `*.dylib`), browsing
  from the current core's folder.
- **Create launcher** is greyed out, saying why, until there's a name, an
  emulator and, for RetroArch, a core. Back warns that the launcher hasn't
  been created only when something was changed from how the screen started:
  going to the pickers and back with nothing chosen, or a switch turned on
  and off again, isn't a change.

A launcher's screen shows its program, arguments and working folder, with:

- **Used by**: the systems and games that use it, each opening its screen.
- **Edit**: change the emulator and core (the same **Emulator** and **Core**
  rows and pickers as Add a launcher), the arguments (from the same presets,
  or your own text), and for global launchers the working folder and whether RetroFE
  restarts after it. Opening it reads the arguments back as their preset when
  they are one (a RetroArch launcher's `-L "<core>" "%ITEM_FILEPATH%"`, as
  downloads write it, shows its core); anything else is custom text, kept as
  written. Choosing another emulator changes only the program unless it's
  another kind (RetroArch to DuckStation): your arguments stay, and a RetroArch
  launcher keeps its core. The screen says who the change reaches, and that
  RetroFE reloads to read it (RetroFE reads launcher files when it loads). **Save** changes only those lines of the launcher's
  file (the **Saved in** row), keeping its comments and any other
  settings; the program must be there, and arguments may only use the
  variables RetroFE fills in (`%ITEM_FILEPATH%`, `%ITEM_NAME%`,
  `%ITEM_DIRECTORY%`, `%RETROFE_PATH%`...; for the command prompt or a batch
  file its own, such as `%APPDATA%`, too). **Put back the original** returns
  the file to what it was before Manage first changed it; a launcher made in
  Manage (added, or renamed) has no such copy, so it isn't offered. Only this
  platform's `launchers.<os>` file changes, and the screen says when another
  platform has one of the same name.
- **RetroArch** (only when it runs RetroArch): the core-wide settings, core
  options and controls of its core, as on a system's screen; see
  [RetroArch settings](#retroarch-settings).
- **The file**: the launcher's file as it is on disk.
- **Rename** (global launchers): type the new name to see every file that
  changes (its file in each `launchers.<os>` folder, the systems' `launcher =`
  lines, the games set to it), then **Rename**. If a step fails, everything is
  put back.
- **Duplicate and edit** and **Delete launcher** (only when nothing uses it).

Changes keep the original in `manage/backups` and take effect when RetroFE
reloads, which it does by itself after the save.

### Downloading emulators

RetroFE can download six emulators and make their launchers: RetroArch, MAME,
DuckStation, PCSX2, PPSSPP and Flycast, on Windows x64, Linux (x86_64 and
arm64) and macOS, each from what the emulator publishes for that system. Not
every emulator has a build everywhere: one that hasn't says "No Linux arm64
build" (or "No macOS build"...) in the list and on its screen, which has no
Install (see below). On any other system the screens only say "Emulator
downloads aren't available on this system." **Download
an emulator** is what the Emulator row of **Add a launcher** (which the bare
install's "Add your first launcher/emulator" opens) opens it as the
Emulator row's picker (see [Launchers](#launchers)); there, installs make no
launcher of their own and the RetroArch cores links aren't shown. It's also
a link right after the Launcher choice of **Add a system**, where installs
make their launchers; coming back, the Launcher choice offers what was just
installed, chosen already when it's the one new launcher.

- **Download an emulator** lists the six with their state ("Not installed,
  1.22.2 available", "Installed 1.22.1, 1.22.2 available", "Installed
  1.22.2"). What's installed shows at once; the versions on offer are checked
  in the background when the screen opens, reusing versions checked within the
  last hour. **Check again** asks GitHub, with a one-minute floor between requests. That's the only time RetroFE asks:
  nothing is checked when RetroFE starts or Manage opens. A note above the
  list shows when versions were last checked, or why a check couldn't be made: offline, or GitHub's limit of 60
  requests an hour reached (six requests per check, about ten checks an hour;
  unauthenticated 304 responses count), with the time to try again. **RetroArch cores**
  shows once RetroArch is installed.
- **An emulator's screen** says what it is, the installed and available
  versions, the download's size, where it comes from
  (`github.com/stenzek/duckstation`, or libretro's server for RetroArch) and
  its launcher. **Install** (or **Update**, when there's a newer version)
  asks first, naming the source: "Download DuckStation from
  github.com/stenzek/duckstation? RetroFE checks the published checksum, but
  not what it contains." That question is the trust step, each time: no
  setting remembers it. While it runs the screen shows the progress
  ("Downloading 45 of 120 MB", "Installing...") and **Stop**; leaving the
  screen stops the download too, and Install later continues it. The result
  names the launcher made (e.g. `DuckStation`; RetroArch's come with its
  cores). **Remove** removes the emulator's files and the launcher it made,
  unless a system or game uses it or it was changed; settings, saves and
  other files the emulator wrote stay, and the message lists them.
  RetroArch's screen has **Cores**, and RetroArch can't be removed while
  cores are installed.
- **RetroArch cores** lists libretro's nightly cores for the system RetroFE
  runs on (Windows, Linux x86_64, macOS arm64 or x86_64), installed ones
  first, with a **System** choice. A core's screen works like an emulator's;
  installing it makes the launcher `RetroArch <core name>`. libretro
  publishes a CRC-32 for each core (checked) and no checksum for RetroArch
  itself, which its screen says.

On **Linux and macOS** the downloads work the same way, with these builds
(the launcher arguments are the Windows ones, not yet tried on either):

- **Linux x86_64:** RetroArch (libretro's `RetroArch.7z`, its AppImage with
  the portable home folder beside it), DuckStation, PCSX2, PPSSPP and Flycast
  (each an AppImage, installed as `emulators/<name>/<Name>.AppImage`, made
  executable), and RetroArch's cores (`.so`). DuckStation's Linux builds are
  only on its rolling release, so its version is the build's date
  (`2026.11.27`). **No MAME** (MAME publishes Windows builds only).
- **Linux arm64:** DuckStation and PPSSPP. No RetroArch (libretro has no
  stable arm64 build), so no cores either; no MAME, PCSX2 or Flycast.
- **macOS:** RetroArch (libretro's disk image, from which `RetroArch.app` is
  copied; nothing in the image is opened or run), DuckStation, PPSSPP and
  Flycast (their `.app` from a zip), and cores (`.dylib`, for the Mac's own
  processor). **No PCSX2** (its macOS build is a `.tar.xz`, not read yet) and
  no MAME.

Launchers go in `launchers.linux/` or `launchers.apple/`, with
`%RETROFE_PATH%/...` paths. Downloads use libcurl there (WinHTTP on Windows).

Downloads, partial downloads and what's installed are kept in
`manage/downloads/` ([FOLDERS.md](FOLDERS.md)); the emulators go in
`emulators/<name>/`. A new launcher, like any change, applies once RetroFE has
reloaded, which it does by itself when the download is done. The design is in
[design/emulator-downloads.md](design/emulator-downloads.md).

### RetroArch settings

A game or system whose launcher runs RetroArch, and such a launcher on
Launchers, gets a **RetroArch** link.
A launcher runs RetroArch when its program is `retroarch` (`retroarch.exe`),
when its arguments load a core (`-L <core>`, `--libretro <core>`), or when it
hands RetroArch a `*_libretro` core through another program (a script, the
RetroArch flatpak). The link's status names the core, or says why there's
nothing to change: **RetroArch not found** (its program, or its
`retroarch.cfg`, isn't there) or **Core not known**.

Manage finds RetroArch's own settings file the way RetroArch does: the
launcher's `--config` (`-c`) file, else `retroarch.cfg` beside the program,
else `%APPDATA%\RetroArch` on Windows, `~/.config/retroarch` on Linux
(`~/.var/app/org.libretro.RetroArch/...` for the flatpak) and
`~/Library/Application Support/RetroArch` on macOS. From it come the folders
RetroArch keeps per-core files in (`rgui_config_directory`,
`input_remapping_directory`; `:` is RetroArch's own folder, as RetroArch
writes it). Each core's files live in a folder named after the core's
**library name** (`Genesis Plus GX`), which Manage takes from its list of
known cores, else from the core's `.info` file; a name from the info file
that RetroArch hasn't confirmed yet (by making that folder) is flagged.

A **game's** RetroArch screen shows the core and launcher and:

- **RetroArch settings**: aspect ratio, smooth picture, shader, bezel
  (overlay), integer scaling, run-ahead, volume and "resume where you left
  off" (saving and loading the game's state automatically). Each row offers
  **Default (…)**, naming what applies without the game's own setting, and a
  few fixed choices. Save writes only the changed keys to
  `<config>/<Core>/<game>.cfg`, which RetroArch reads on top of the core's
  `<Core>.cfg` and `retroarch.cfg`; a file left with nothing that differs is
  removed.
- **Core options**: the core's options Manage knows (a few per core: region,
  sprite limit, frameskip...). Choose one to change it. RetroArch reads one
  options file per game, so a game's own `<game>.opt` starts as a copy of the
  core's `<Core>.opt` (or, while the core has none, of its entries in
  RetroArch's all-cores `retroarch-core-options.cfg`), and is removed again
  when it ends up the same. A game whose name can't be a file name, or is the
  core's own name, can't have settings of its own, and its screen says so.
- **Controls**: whether the stick moves the D-pad, and what each of player
  1's buttons sends (another button, or nothing), in
  `<remaps>/<Core>/<game>.rmp`, with the same one-file rule.
- **Use the system's settings** removes the game's own file for that screen
  (it's kept in `manage/backups`), and **Put back the original** puts back the
  file as it was before Manage first changed it. Each screen's **Saved in** row
  names the file it writes; **Undo changes** drops edits not saved yet.

A **system's** (or a launcher's) RetroArch screen edits the core-wide `<Core>.cfg`, `.opt` and
`.rmp` instead, and says which systems it reaches: every system whose
launcher runs that core (and any game set to such a launcher), unless a game
has a file of its own. RetroArch reads these files each time it starts a
game, so nothing needs reloading. When `retroarch.cfg` turns off
`auto_overrides_enable`, `game_specific_options` or `auto_remaps_enable`, the
screen says those files won't be used.

### Themes

**Manage > Themes** lists the layouts in `layouts/`, each with what it is:
which one RetroFE uses, its size and orientation, whether it was made with
the theme editor or by hand, and which pages it has (the main page, other
main pages such as `layout 4x3`, a splash page, pages for particular
collections). Choosing one shows a picture of it (its `preview.png`, else the
first picture its splash page shows, else its main page's background), the
details and what you can do with it:

| Button | What it does |
|--------|--------------|
| Use this theme | Sets `layout` in your settings; RetroFE reloads to switch to it. Not for a theme without `splash.xml` (RetroFE wouldn't start); a theme made with the editor needs a wheel too. |
| Edit this theme | Opens the [theme editor](THEME_EDITOR.md): its widgets for an editor-made theme; for a hand-made one, the [layout editor](THEME_EDITOR.md#hand-made-themes-the-layout-editor), which changes the elements its pages already have in place. |
| Duplicate this theme | Copies the theme as "*name* Copy". Editor-made themes only. |
| Delete this theme | Under Actions. Deletes the theme's folder, after a second Select. Editor-made themes only, and not the one in use. |

**New theme** at the top of the list makes an editor-made theme: give it a
name and choose landscape (1920 x 1080) or portrait (1080 x 1920). It starts
empty; Edit it to place a wheel, titles, art and video.

Hand-made themes, Aeon Nox included, can be used and edited but not
duplicated or deleted here. Their details say how Edit works for them: the
layout editor moves, resizes and changes the attributes of a page's
elements, copies, deletes and adds them, and edits their animations,
rewriting only what changes. The first save of a page keeps its
original in `manage/backups/layouts/<theme>/`, and *Put back the original*
restores it.

### Controls

**Settings > Controls** lists every control RetroFE reads from
`controls.conf` (see [CONTROLS.md](CONTROLS.md)), grouped as Essential,
Navigation, Playlists and favourites, Admin, Advanced, Combos and Jukebox,
each with its inputs in short words ("Key Return, Pad A, D-pad up, Joy
button 0 (unmapped)": unmapped means only on joysticks SDL has no controller
mapping for, such as arcade encoders), plus the dead zone for sticks and
triggers. A control's own screen gives each input in full. A line at the top points out inputs RetroFE doesn't
recognise (it skips them).

Choosing a control shows its inputs, one per row (with the token as
`controls.conf` writes it), where its value comes from, and which other
controls share an input. From there:

- **Add an input (press it now)**: then press the key, joystick or
  controller button, d-pad, stick or trigger within 5 seconds. It's added when
  you let go. Every input can be added, Escape and Back's own included, so
  the ways out are to press nothing for 5 seconds or to hold an input down
  for 2 seconds. A pad SDL knows as a game controller is added by its
  controller name (`joyA`, `joyDPUp`, `joyLeftY-`), which means the same
  button on any pad; other joysticks by number (`joyButton3`, `joyHat0Up`,
  `joyAxis1-`). Inputs are added for any pad (no `joy0`). The mouse isn't
  captured. Open Settings takes keyboard keys only; a combo takes two inputs.
  An input another control already uses is added with a warning (it then
  does both), also when it's the same button under another name on a pad
  connected now (`joyA` and `joyButton1` on a DualShock read through
  DirectInput, from SDL's mapping). A key whose name has a comma
  (`Keypad ,`) can't be added: `controls.conf` couldn't hold it.
- Choosing an input opens it, with **Remove this input**.
- **Put back the default**: RetroFE's built-in inputs for the control
  (Return, A on a pad, and button 0 on a joystick SDL has no mapping for,
  for Select; F10 for Open Settings), or none for controls that have no
  default.

Changes to every control are kept together until **Save** (on the list or a
control's screen); **Undo changes** drops them, and leaving the list with
changes asks first (and closing the window after that warns again before
it quits). Save refuses a change that leaves Up, Down, Select or
Back with no input that works, so you can't lock yourself out; a control
already left empty in the file (`back =` on a kiosk) doesn't hold up other
changes. Open Settings without a keyboard key is F10, and the screen says so. Each value
is written where it comes from now: the `controlsN.conf` that sets it (the
last one wins, as RetroFE reads them), otherwise `controls.conf` (made from
the built-in controls when there isn't one). Only that line changes;
comments, order and line endings stay, and the original file is kept in
`manage/backups/` before the first change. RetroFE reads its controls again
straight after Save, so the new inputs work at once, in Manage too (the page
shown keeps its layout's `controls - <type>.conf` on top). The screens show
`controls.conf` and `controls1..9.conf`, not a layout's own file.

### Styling the screens

A screen is drawn as a page from your layout, so it can use backgrounds,
images, video, text and animations like any other page. RetroFE looks for:

1. `layouts/<layout>/forms/<screen>/layout.xml` for one screen, by form id:
   `settings`, `manage`, `games`, `menus`, `systems`,
   `videos`, `emulators`, `themes`, or any screen those open
2. `layouts/<layout>/forms/layout.xml` for all of them
3. otherwise its built-in form page

When collections are drawn with another page, such as `layout 4x3` from
`randomLayout = layout 4x3`, RetroFE first looks for
`forms/<screen>/layout 4x3.xml`, then `forms/layout 4x3.xml`, then the two
`layout.xml` files above. The keyboard does the same in `forms/keyboard/`.

The page places the form with a `<form>` element:

```xml
<layout width="1920" height="1080" font="fonts/standard.ttf" loadFontSize="40">
  <image src="images/settings_background.png" x="0" y="0" width="1920" height="1080"/>
  <form x="center" y="center" xOrigin="center" yOrigin="center" width="1200" height="900"
        fontSize="32" fontColor="c8c8c8" focusColor="ffffff"
        rowHeight="50" labelWidth="400"
        focusBackgroundColor="3d6fb6" focusBackgroundAlpha="0.55"
        backgroundColor="14181e" backgroundAlpha="0.9" layer="2"/>
</layout>
```

| Attribute | Meaning |
|-----------|---------|
| `x`, `y`, `width`, `height`, `xOrigin`, `yOrigin`, `layer`, `alpha`, `monitor` | As for other components |
| `font`, `fontSize`, `fontColor`, `loadFontSize` | Text, as for `<text>` |
| `focusColor` | Text color of the focused row (default `ffffff`) |
| `columnGap` | Space between result columns in layout pixels (default 1.5 x `fontSize`) |
| `textInset` | Inset of left-aligned row text in layout pixels (default 0.35 x `fontSize`) |
| `rowHeight` | Height of each row (default 1.6 x `fontSize`) |
| `labelWidth` | Width of the label column (default 40% of the width) |
| `focusBackgroundColor`, `focusBackgroundAlpha` | Highlight behind the focused row |
| `focusImage` | Image drawn behind the focused row instead, relative to the page's folder |
| `backgroundColor`, `backgroundAlpha` | Panel behind the form |
| `pickerBackgroundColor`, `pickerBackgroundAlpha` | Choice picker panel color and opacity (default color: form background if its alpha is at least 0.9, otherwise `101820`; default alpha: 0.96) |
| `noteAlpha` | Opacity of help text and notes (default 0.55) |
| `disabledAlpha` | Opacity of fields that can't be changed right now (default 0.35) |
| `onText`, `offText` | How switches read (default `On` / `Off`) |
| `rowDetailColor`, `rowDetailAlpha` | Color and opacity of a result's detail on the right, and of a link's status and marker (default `fontColor` at 0.7) |
| `linkMarker` | Text at the right of a link (default `>`; empty for none) |
| `backButton` | The back button at the end of the bar (default yes; `no` leaves it out, and Back, Escape and the hints still go back) |
| `crumbAlpha` | Opacity of the earlier screens in the title row's path (default 0.6, in the title's color) |
| `headerColor`, `headerAlpha` | Section headers and results' labels (default `fontColor` at 0.7) |
| `separatorColor`, `separatorAlpha` | A thin line under section headers and between the rows of a results list (default alpha 0: none) |
| `imageBackgroundColor`, `imageBackgroundAlpha` | Backing behind pictures and results' thumbnail boxes (default alpha 0: none) |
| `statusColor` | The message an action that did something leaves above the hints (default `fontColor`) |
| `infoColor` | The message when nothing happened (cancelled, undone, nothing to do) and "press it now" prompts (default `fontColor`) |
| `errorColor` | Error messages, and the question of a button waiting for confirmation (default `fontColor`) |
| `confirmBackgroundColor`, `confirmBackgroundAlpha` | Tint over a button waiting for a second Select to confirm (default alpha 0: none) |
| `progressColor`, `progressAlpha` | Progress fill (default `focusBackgroundColor` at 1) |
| `progressBackgroundColor`, `progressBackgroundAlpha` | Progress track (default `fontColor` at 0.15) |
| `progressHeight` | Progress bar height as a fraction of the row (default 0.3) |
| `warningColor` | Statuses, values, notes and results' details RetroFE marks as a warning, e.g. "Won't start", "Missing" (default `errorColor`) |
| `successColor` | The same marked as good news (default `statusColor`); `errorColor` is used for ones marked broken |
| `buttonColor`, `buttonAlpha` | Behind the pinned bar's buttons that aren't focused (default white at 0.06; alpha 0: none). The focused one gets `focusImage` or the focus background. |
| `pinActions` | `no` leaves a screen's buttons where the form puts them instead of in a bar pinned at the bottom |
| `title` | `no` hides the screen's title |
| `titleDetail` | A value drawn at the right of the title row, smaller, in `infoColor`; nothing when it's empty. `titleDetail="info:pendingChanges"` shows the changes waiting for a reload ("2 changes waiting") while something holds it, as the built-in page and Aeon Nox do. Default: none. |
| `hints` | `no` hides the controls hint at the bottom |

Text that doesn't fit its column ends in `...`; a result's detail gets the
room it needs, up to about half the row when the name needs the rest. Long
notes and values wrap, breaking long paths where they reach the edge.

The **title row** at the top shows the path to the screen, e.g. "Manage >
Launchers > Add a launcher": each screen's title (a bound one too, such as a
launcher's name, read again after a reload), the earlier ones fainter
(`crumbAlpha`). The file browser's screens read "Choose a folder" (or "Choose a
file") for its places and the folder's name inside one. When it doesn't
fit, the oldest go first and "... >" stands in for them; the current title is
cut short last. Clicking or tapping an earlier screen goes back to it, as
pressing Back that many times would: a screen with unsaved changes stops it
there with its warning, and a second click goes on. It stays in view while the
rows scroll.

From the bottom up, the form has the hints, the status line after an action,
then the **pinned bar**: the form's first `<actions>` and any straight after it
(see `pin` below), with a line over it (`separatorColor`). The rows scroll
above it. The bar always ends with the **back button**, at its right: it reads
**Cancel** when leaving would drop unsaved changes (the ones the leave warning
asks about), **Close** on the first screen, where it closes Manage, and
**Back** otherwise; a form can name it with `back="..."` (Filters says
Done). Pressing it is pressing Back, warning included. Up, Down, Left, Right
and Page Down reach it like the bar's other buttons; Page Down goes to it only
when the bar has nothing else, and Back, Escape and the mouse's side button go
back without focusing it. On a screen with only notes, Left/Right still page
them. Hints use one line. Letter jump is dropped first when space is
short, then paging; the primary action and Back have priority. On note-only
screens, Up/Down scroll the notes. Page Up/Down scroll a page when no row
takes focus, including when focus is in a bar. Left/Right chooses the bar
buttons, or pages the notes when there is no bar.

On a bare install, M / left trigger and N / right trigger jump to the
previous and next letter in results lists. Games keeps Left/Right paging,
so both page and letter jumps are available.

#### The help panel

A `<formHelp>` element on the same page draws a panel for the focused row:
its picture (a result's thumbnail such as a game's art, a field's `preview`,
or else the screen's `<image>`, e.g. a game's or a system's logo), its name,
its status (a link's status, a result's detail, why a button can't run) and
its help. With one, the rows stay compact: fields' `help`, "Set in ..." and
the screen's `<image>` move to the panel, and so do notes marked `panel="yes"`
(shown for rows with no help of their own). Aeon Nox draws it as a second
panel beside the rows, as on Home.

```xml
<formHelp x="1286" y="90" width="578" height="930" font="fonts/RobotoCondensed-Regular.ttf"
          fontSize="32" fontColor="e6e6e6" headingColor="ffffff" headingFont="fonts/Oswald-Bold.ttf"
          headingScale="1.5" detailColor="a9d8f5" warningColor="f2c46d" errorColor="ff9a8a"
          pictureHeight="300" imageBackgroundColor="000000" imageBackgroundAlpha="0.35" layer="3"
          defaultImage="../collections/Home/medium_artwork/icon/Manage.png">
  <defaultImage forms="settings control*" src="../collections/Home/medium_artwork/icon/Settings.png"/>
</formHelp>
```

| Attribute | Meaning |
|-----------|---------|
| `x`, `y`, `width`, `height`, `xOrigin`, `yOrigin`, `layer`, `alpha`, `monitor` | As for other components; tweens work too |
| `font`, `fontSize`, `fontColor`, `loadFontSize` | The help text |
| `headingColor`, `headingFont`, `headingScale` | The row's name: its color, another face (e.g. the theme's title font), and size relative to `fontSize` (default 1.2) |
| `detailColor`, `detailAlpha` | The row's status (default `fontColor` at 1) |
| `warningColor`, `errorColor`, `successColor` | The status when it's marked a warning, broken or good news |
| `noteAlpha` | Opacity of the help text (default 0.85) |
| `pictureHeight` | Height of the picture's box above the text (default 45% of the panel); without a picture the text starts at the top |
| `pictureWidth` | More than 0: the picture on the left, that wide, and the text beside it (for a wide, low panel) |
| `imageBackgroundColor`, `imageBackgroundAlpha` | Behind a row's picture (default alpha 0: none) |
| `defaultImage` | A picture for rows without one, never drawn larger than its file (so an icon stays crisp). `<defaultImage forms="..." src="..."/>` children pick another for some screens by form id; `control*` matches every id starting with `control`. |

It follows the page's first `<form>`.

Set `formsRenderer = imgui` in `settings.conf` to draw the screens with Dear
ImGui instead, for example while developing. They show the same path above
the form, the earlier screens as small buttons, and end with Apply (on a
picker) and the same back button.

### The on-screen keyboard

Editing a text, number or path field shows an on-screen keyboard, so you can
type with a gamepad or arcade controls: the directions move between keys,
Select presses one, Back cancels. Click or tap keys to type; a click or tap outside the keyboard finishes typing. Shift switches to capitals and symbols, and
number fields get a number pad. A one-line field has a row for paths and
addresses: `.` `/` `\` `:` `-` `_` (whatever Shift says) and the cursor keys
`<-`, `->`, **Home** and **End**, so the middle of a long value (a launcher's
arguments) can be changed; the box at the top shows the cursor (`_`) where it
is. A multi-line field adds a **New line** key and a row of cursor keys (`<-`,
`->`, **Line up**, **Line down**); **Done** keeps the text, and the box at the
top shows the line the cursor is on. RetroFE's letterUp and letterDown
controls move the cursor left and right on any keyboard. Each keyboard starts
on the key you last typed with on one of its kind (letters, lines, numbers),
only letters, digits, symbols and Space, until RetroFE quits. Typing on a real keyboard puts the
on-screen one away for that edit; finish with Enter (Ctrl+Enter in a
multi-line field) or cancel with Escape. Set `onScreenKeyboard = no` to never
show it. The theme editor draws its own keyboard with the same keys (it isn't
styled by the layout).

A layout styles it with `layouts/<layout>/forms/keyboard/layout.xml`, a page
with a `<keyboard>` element; it's drawn over the screen being edited:

```xml
<layout width="1920" height="1080" font="fonts/standard.ttf" loadFontSize="40">
  <keyboard x="center" y="1050" xOrigin="center" yOrigin="bottom" width="1400" height="660"
            fontSize="36" fontColor="c8c8c8" focusColor="ffffff"
            keyColor="ffffff" keyAlpha="0.07" focusKeyColor="3d6fb6" focusKeyAlpha="0.75"
            backgroundColor="0d1014" backgroundAlpha="1" layer="1"/>
</layout>
```

| Attribute | Meaning |
|-----------|---------|
| `x`, `y`, `width`, `height`, `xOrigin`, `yOrigin`, `layer`, `alpha`, `monitor` | As for other components |
| `font`, `fontSize`, `fontColor`, `loadFontSize` | Text, as for `<text>` |
| `focusColor` | Text color of the focused key (default `ffffff`) |
| `keyColor`, `keyAlpha` | Key background (default white at 0.07) |
| `focusKeyColor`, `focusKeyAlpha` | Focused key background |
| `keyImage`, `focusKeyImage` | Images drawn for keys instead, relative to the page's folder |
| `keySpacing` | Gap between keys (default a quarter of `fontSize`) |
| `backgroundColor`, `backgroundAlpha` | Panel behind the keyboard |
| `noteAlpha` | Opacity of the field name and hints (default 0.55) |
| `hints` | `no` hides the controls hint at the bottom |

### Changing what a screen contains

The fields themselves are also XML. RetroFE's built-in screens are in
`RetroFE/Source/Forms/BuiltinForms.cpp` and, for the Manage sections,
`RetroFE/Source/Manager/<Section>/<Section>Forms.cpp`; a layout can replace
one with `layouts/<layout>/forms/<screen>.xml`:

```xml
<form id="settings" title="Settings">
  <section label="Display">
    <toggle label="Fullscreen" bind="settings:fullscreen"/>
    <text label="Width" bind="settings:horizontal" hint="pixels, stretch or auto" enabledWhen="!settings:fullscreen"/>
  </section>
  <actions>
    <button label="Save" action="settings.save" primary="yes"/>
  </actions>
</form>
```

| Element | Field |
|---------|-------|
| `section` | A titled group of fields |
| `actions` | Buttons. The form's first top-level `actions`, and any straight after it, are drawn as the pinned bar; `pin="no"` keeps one (and those after it) in place. |
| `text`, `folder`, `file` | Text, a folder path, or a file path. Select on a `folder` or `file` opens the [file browser](#choosing-a-folder-or-a-file): `filter` names the kind of file ("Programs") and `pattern` (`*.exe;*.bat`) which files it lists; `start` is a value giving the folder it opens in when the field is empty (a folder, or a slot's place like `.../logo/Sonic.*`, e.g. `start="game:slot:place"`); `matching` on a `folder` is a value listing extensions (`zip,7z`) whose files each folder counts, e.g. `matching="system:addExtensions"`. `live="yes"` on `text` passes every change on while typing, e.g. for a search box. `multiline="yes"` makes `text` several lines, `rows` high (default 4), wrapped at spaces, with "..." when there's more than fits; the value keeps a `\n` between lines. |
| `toggle` | On or off |
| `number` | A whole number (`min`, `max`) |
| `choice` | One of a list (`picker="yes"` opens a dropdown on Select) (`options` is `layouts`, `collections`, `displays` or `screenSizes`, or a section's, e.g. `emulator:presets`) |
| `list` | A read-only list (`empty` is shown when there's nothing in it) |
| `note` | Text: `value`, or with `bind` a value from RetroFE; hidden when empty. `severity="warning"` (or `error`, `ok`) colors it when RetroFE doesn't say; `panel="yes"` puts it in a help panel instead of the rows when the page has one. |
| `value` | A label and a read-only value, e.g. `<value label="Year" bind="game:year"/>`; hidden when empty |
| `progress` | A progress bar bound to a fraction from 0 to 1, or `busy` for an indeterminate bar; hidden when empty or invalid |
| `image` | A picture whose file `bind` gives, `rows` high (default 4), keeping its shape; hidden when there's no file or it can't be loaded |
| `button` | Runs an `action`. With `confirm="Delete this game?"` the first Select asks that, and a second one runs it; anything else cancels. `{bind:<key>}` in the question is that binding's value when it's asked, e.g. `confirm="Download {bind:download:name}?"`. `primary="yes"` applies to a button in the pinned `<actions>` bar. It marks the button that saves the fields; its Page down hint turns green after an edit when it can run. |
| `link` | Opens the screen `open` (a form id), with this screen's parameters; `status` is shown on the right; help appears in the help panel, or on the hint line when there is no panel (ImGui: a tooltip). With `pickFor="emulator:newCore"` it opens that screen as a picker for that binding (see [Screens and parameters](#screens-and-parameters)). |
| `results` | Rows to choose from, e.g. games matching a search. Select opens the screen `open` for that row: its id as the parameter `param` (default `id`), plus whatever else the row needs to find its record. `limit` rows at most (default 200), with a note saying how many there are in all; `empty` is shown when there are none. Left/Right page through them, or with `jump="letter"` jump to the previous or next letter; letterUp/letterDown do that in any list. A row that stands for a screen to go to rather than a record ("Add a launcher called lr-stella2014", a system's "Games  622 games") is drawn with the link marker, like a `link`. With `columns="Version\|Status"` the list is a table: a header line with those names, then each row's label and its values in aligned columns (the provider fills `Row::columns`). Column positions are worked out from all the rows, so they don't move while scrolling; the label keeps at least 40% of the width and long text is cut with "...". The row's severity colours the last column, and `detail` isn't drawn. |

On `<form>`, `back="Done"` names the back button at the end of the bar
(default: Cancel, Close or Back, as above), and `marked="download:justInstalled"`
names a value that, when set, is the row a picker marks first (else the
field's value).

Every field can have `label`, `hint` (shown while empty), `help` (shown
under it, or in the help panel), `preview` (a value giving a picture's file,
shown in the help panel while the field is focused), `status` (a value shown
under it), `enabledWhen` (a value that must
be on, or `!value` for off; the field is greyed out otherwise), `visibleWhen`
(the same, but the field is hidden) and `default`. On `<form>`, `bind` gives
a value to use as the title when it has one, e.g. `bind="game:title"`.
`focus="emulator:newName"` names a field by its binding, action, or open target
to focus when the form first opens. If it is hidden or cannot take focus, the
first focusable row is used; returning to a form restores its previous focus.
A field with `autofocus="no"` is never the row a form opens on (the file
browser's "Browse with Windows..." is listed first but isn't focused first).

Buttons in the pinned `<actions>` bar that save the fields use `primary="yes"` (Save, Add system, Create,
or Use this file). After an edit, the Page down hint is green only when its
target is a primary button that can run. Without a primary button there is
no green hint.

#### Screens and parameters

A screen can open other screens: a `link`, a row of `results`, or an action.
Each opened screen goes on top of the one it came from, and Back returns.
Screens can have **parameters**: choosing a row from
`<results bind="game:search" open="game"/>` opens the `game` form with
`id` (and, say, `collection`) set to that game, and a `link` from there
passes them on. A row opens only its own parameters, never the current
screen's, so nothing carries over from an unrelated screen. Forms read them
as `param:<name>`, e.g. `<value label="Id" bind="param:id"/>`.

**Pickers.** A screen can be opened to choose a value for a field of the
screen under it: open it with the parameter `pickFor` set to that field's
binding (e.g. `pickFor=emulator:newCore`; a `link` with `pickFor="..."`
does), plus whatever else its provider needs. Manage reads the binding's value as the picker opens (the parameter
`pickValue`, unless the opener sets it) and drops both from what a link on
the picker opens. On a picker, results rows that carry a pick value
(`Row::pick`, set by the provider) are chosen rather than opened: Select or
a click marks the row with `*` and keeps it highlighted. The mark starts on
the row the form's `marked=` value names (e.g. the emulator just installed
from it), else on the row of the field's value. The bar gets **Apply** (primary), which sets
the field to the marked row's value on the screen under the picker, as
typing it would (not saved), and goes back there; it's dimmed until another
row is marked. The back button reads **Cancel** and leaves the field as it
was. Rows without a pick value act as anywhere else, e.g. open a screen to
install something first; a provider that needs to know where they were
opened from passes that in the row's parameters (the emulator downloads
pass `forLauncher=yes`). A `file` field with `pick="yes"` on a picker picks
the file chosen in the browser, or a path typed into it: it's applied at
once, as Apply would. Both renderers do this. Page Down on a picker goes to
Apply, also while it can't run (its hint says why), and the "Page down:
Apply" hint is green when it can.

A screen with unsaved changes can ask before you leave it (Back, Escape,
the back button, F10, the ImGui window's close button, or closing RetroFE's window): it says so once, and
leaving the same way again drops the changes. A click on an earlier screen
in the title row is leaving with Back. Each way of leaving gets its
own warning first: after Back warned, F10 or a window close warns again
rather than leaving, and a window close says that closing it again quits
("... or close the window again to quit and discard them."). Moving on the
screen in between starts over.

The message an action leaves is green when it did something, red (with a
`!`) for an error or a warning, and plain when nothing happened: a capture
cancelled or timed out, Undo changes, "is already ..." (the layout's
`infoColor`, below). Confirmation questions use the error color without a `!`;
a long question wraps above the button bar.

`bind` says what a field shows and changes:

- `settings:<key>`: a setting from `settings.conf`. Changes are kept until
  `settings.save`. `default` is the value RetroFE uses when no file sets it.
  `settings:screenSize` is `horizontal` and `vertical` as one choice
  (`options="screenSizes"`: `stretch`, `1920x1080`..., `custom`);
  `info:customScreenSize` is on while it's `custom`.
- `draft:<key>`: input for an action, such as a new system's name.
  `default` is its starting value.
- `param:<name>`: the screen's parameters (read-only).
- `info:<key>`: read-only: `info:collections` (a list), `info:romCount`,
  `info:pendingChanges` (the changes waiting for a reload, or nothing),
  `info:source:<binding>` (the file a `settings:` value comes from, when it
  isn't `settings.conf`), and for `visibleWhen` `info:hasLaunchers` (the
  Launchers list, including newly created launchers), `info:hasCollections`
  (counting systems added since Manage opened), `info:hasPendingChanges` and
  `info:customScreenSize`.
- Other prefixes, such as `game:`, come from the Manage sections that provide
  them; see [design/manage-forms.md](design/manage-forms.md).

Actions:

| Action | Does |
|--------|------|
| `settings.save` | Writes the changed settings |
| `collection.create` | Creates a system (collection) from `draft:name`, `draft:romPath`, `draft:extensions`, `draft:executable` and `draft:arguments` |
| `changes.apply` | Reloads RetroFE now, then opens the hub again (legacy action) |
| `open.<form>` | Opens a screen with this screen's parameters, like a `link`, e.g. `open.controls` |
| `back` | Returns to the previous screen, e.g. for a Done button |

### For developers: providers

Each Manage section serves its own bindings through a **provider**
(`RetroFE/Source/Manager/Provider.h`): a `game` provider answers `game:title`,
`game:search` rows, `options="game:genres"` and actions like `game.save`, and
gets the screen's parameters with every call. An action can open a screen or
go back once it succeeds, or ask for the next input the user presses
(`Result::capture`, as Settings > Controls does), a provider can object to
leaving a screen with unsaved changes (which also holds the automatic reload),
and it can ask RetroFE to reload once nothing holds it (which the "changes
waiting" line counts while something does). Its view state (`saveView`:
searches, filters) is carried across the reload. An action can also reload now
and come back to a screen (`Result::reload` with `open`).
How to add a section, its forms and its provider is in
[design/manage-forms.md](design/manage-forms.md).

## The default layout: Aeon Nox

RetroFE's default layout is **Aeon Nox**, David Horowitz's theme after Kodi's
Aeon Nox skin. The built-in settings RetroFE runs on when there's no
`settings.conf` say `layout = Aeon Nox`, and so does the `settings.conf` it
creates from them (ManagerModel's `initialSettings`, when Settings or Manage
first saves something). An existing `settings.conf` without a `layout` line
gets RetroFE's built-in pages, as before, and so does any install where the
`layouts/Aeon Nox` folder isn't there. `layouts/Aeon Nox/NOTICE.txt` says
where the theme comes from and what this fork changed. It styles everything
above, so it's a working example:

| File in `layouts/Aeon Nox/` | Draws |
|-----------------------------|-------|
| `layout.xml` | A collection's games: the information wall and box art. Every collection of games without a page of its own uses it. |
| `collections/_menu/layout/layout.xml` | Menus of collections, such as Browse: one logo per collection, or its name when there's no logo (see below) |
| `collections/_videos/layout/layout.xml` | Video collections (`type = videos`): the list, and the selected video playing beside it |
| `collections/_videos/layout/player.xml` | Where a video collection that plays in RetroFE plays a video, full screen |
| `collections/Home/layout/layout.xml` | Home, in the same style |
| `collections/Home/medium_artwork/` | Home's artwork and text: `logo/`, `icon/`, `tagline/` and `description/`, each with a file per item (`Manage.png`, `Manage.txt`...) |
| `forms/layout.xml` | Settings, Manage and the other screens: the rows on the left and a help panel on the right with the focused row's picture (or Home's icon for that part: Manage, Settings), name in Oswald, status and help. Roboto Condensed at 38 (notes at 32), notes at 0.8 opacity, so they read from a cabinet. |
| `forms/keyboard/layout.xml` | The on-screen keyboard |
| `layout 4x3.xml` next to each `layout.xml` | 4:3 versions, used with `randomLayout = layout 4x3` |

The pages are generated from upstream's theme by `Scripts/aeon-nox/`.

The wheels of menus and Home have `repeatItems="no"` on their
`<menu>`: with fewer items than the wheel has places, each is drawn once
around the selected one (Browse's Main menu with one system shows it once,
not five times). Any layout can use it; without it a short list repeats to
fill the menu, as RetroFE always did.

### Which page a collection gets

Every collection, Home included, is a page of its own. RetroFE
takes it from the first of these that the layout has:

1. `collections/<collection>/layout/`, the collection's own pages
2. `collections/_videos/layout/`, when the collection is a **video collection**
   (`type = videos` in its `info.conf`)
3. `collections/_menu/layout/`, when the collection is a **menu**: it has items
   and they're all collections (from `menu.txt` or `menu/`), like Main, a
   "Consoles" menu or Home. A menu that's still empty is drawn like a collection
   of games.
4. the layout's own folder

A video collection's own files are its `video` media (unless `media.video` is
set or it has a `medium_artwork/video` folder), so `<reloadableVideo
type="video">` shows the selected video. Its **player page** is `player.xml`
(or `player 4x3.xml` for the page `layout 4x3`) in its own folder, then in
`collections/_videos/layout/`, else RetroFE's built-in one. RetroFE gives the
player page the list the collection's page shows: it needs a `<menu>` (it can
be invisible, as in Aeon Nox's), and a `<reloadableVideo type="video"
jukebox="true">` so Select can pause it and RetroFE knows when it ends; a page
without either is replaced by the built-in one (log.txt says why). The list
page's sounds are off while a video plays, so give the player page its own
`<sound type="load">` for a sound as it opens (Aeon Nox plays `select.wav`). Texts
of type `title`, `collectionIndexSize`, `isPaused`, `current` and `duration`
follow the video playing, and `onHighlightEnter` runs when it changes.

The collection's `layoutFromAnotherCollection` setting still wins over all of
these. In each folder RetroFE uses `layout.xml`, or the page `randomLayout`
picked (`layout 4x3.xml`...), falling back to the layout's own folder for a
page the folder doesn't have.

Things worth knowing when you make your own:

- A page's list is at `menuIndex` 0, and a page starts with `onEnter`. Tweens
  that only use `onMenuEnter` for a deeper menu never run.
- Home's items are built in, so their artwork comes from the layout: `mode="layout"` on a `<menu>`, `reloadableImage` or
  `reloadableScrollingText` reads
  `layouts/<layout>/collections/<collection>/medium_artwork/<type>/<item>`.
  `reloadableScrollingText` with `direction="vertical"` and `startPosition="0"`
  shows a text file as wrapped text that only scrolls when it doesn't fit.
- `src` paths are relative to the page's own folder. RetroFE falls back to the
  layout's folder but logs an error first, so pages in `collections/<name>/layout/`
  use `../../../images/...`. Fonts are always relative to the layout's folder.
- Form and keyboard pages have no selected item, so reloadable components show
  nothing there (not even `type="time"`). To show a collection's artwork, leave
  part of the page behind visible: a form page covers only what it draws.
- A label that should only appear with its value can be the value's prefix
  (`singlePrefix` and `pluralPrefix`) padded with spaces and cut off by
  `maxWidth`; the games page's Publisher, Genre and the rest do this.
- Text stops at `maxWidth`, even mid-word, so leave names room: Aeon Nox draws
  names without a logo at 48 px in 460 px, its logos being 480 px apart.
