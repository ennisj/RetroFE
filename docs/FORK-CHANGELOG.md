# Fork changelog

What changed in this fork of CoinOPS RetroFE, round by round. Upstream's
changes are in [../CHANGELOG.md](../CHANGELOG.md). Open questions and the
reasoning behind choices are in [DECISIONS.md](DECISIONS.md).

## Round 49–50 — the bar by Up/Down, and setup automations (2026-12-02)

Choices in M58 of [DECISIONS.md](DECISIONS.md).

- Up and Down move along a form's bar, so Settings' Close can be reached.
- `retrofe --automate FILE` runs a setup recipe through Manage in the
  window: downloads, Add a system, Add games, with a report per recipe.
  `--automate-quit` closes RetroFE when done, with an exit code.
- The test drive gets `base\` (a fresh install of the current build) and
  `automation\` (recipes and .bat files): Reset RetroFE-<name>, Set up
  RetroFE-Starter (RetroArch, three cores, NES/Genesis/MAME), and Set up /
  Continue RetroFE-Large (every emulator and core, 66 OneSauce systems).
  `reset_test_install.py` resets an install from Linux.
- Windows CI runs a recipe in the real window on every build.
- `RetroFE-OnesaUCE` and its fixture are gone.

## Round 47–48 — a OneSauce test install, and arrow presses never lost (2026-12-02)

Choices in M57 of [DECISIONS.md](DECISIONS.md).

- Each Left/Right (and Up/Down) press moves the menu exactly one item, also
  when it comes while the menu is still moving or its art is changing.
  Before, such a tap was dropped, so the next one seemed to skip an item;
  slower-scrolling themes (OneSauce's Aeon Nox) lost more of them.
- `RetroFE-OnesaUCE` on the test drive runs OneSauce's own settings, menus
  and Aeon Nox theme, in OneSauce's folder layout, with one system in each
  submenu (`fixtures/onesauce.txt`).
- CI checks where the main menu ends up after bursts of taps, with our Aeon
  Nox and with OneSauce's scroll settings.

## Round 46 — tables, breadcrumbs, pickers, and changes at once (2026-11-29)

Choices in M56 of [DECISIONS.md](DECISIONS.md).

- Download an emulator and RetroArch cores are tables of Version and Status
  (Installed, Not installed, Needs update); Launchers shows Used by and
  Status, without "Global" and the program file. "Last checked at" has the
  date.
- Install and Update run without a confirmation or checksum warning.
- The title is a trail of screens ("Manage > Launchers > Add a launcher");
  click one to go back there.
- The back button is at the end of the bottom bar and says Back, Cancel or
  Close as fits the screen.
- Choosing from a list for a field: Select marks (*), Apply returns, Cancel
  leaves it as it was.
- Add a launcher: Emulator and Core rows pick from the download lists, with
  Add Custom Emulator / Add Custom Core for files you already have. Fixed the
  "hasn't been created yet" warning with Create greyed out.
- Saved changes apply at once: a moment after you stop pressing things,
  RetroFE reloads and Manage comes back where you were, with your searches
  and the save's message. It waits while anything unsaved or running would
  be cut short (and while the theme editor is open). "Apply changes now" is
  gone.
- Leaving a form you've started (Add a system, New menu, New theme, a file
  chosen for a media slot, a folder chosen on Add games) now asks first, as
  Add a launcher did.
- Browse with Windows is first in the file browser; row text has a little
  space from the highlight; long hub labels aren't cut short.
- Reviewed by Claude Fable before merging (your yes); its findings are fixed.

## Round 45 — fixes from the review of rounds 42–44 (2026-11-29)

Choices in M55 of [DECISIONS.md](DECISIONS.md).

- The pointer appears in Manage once the mouse is used, also on installs that
  hide it (`hideMouse=true`); a click while it is hidden only shows it.
- Mouse buttons mapped to RetroFE controls (a trackball's Select, say) act as
  those controls again on layout-drawn screens. Double clicks are ignored.
- A disabled setting or button no longer acts on a click and then Select.
- Clicking elsewhere while typing finishes the typing and acts on the click.
  The on-screen keyboard's keys can be clicked or tapped.
- "< Back" stays at the top while long lists scroll. The wheel scrolls the
  list three rows a notch, in the direction the OS sets.
- The mouse's side button goes back on ImGui screens too, and their Back
  button is no longer in keyboard/pad navigation.
- Clicks land correctly in mirror (cocktail) mode.
- The System dropdown opens beside its field; Search ignores stray spaces and
  says "No cores match." when nothing does.
- The Add games bar follows bytes copied, so one large ISO no longer shows
  full from the start.
- Firmer tests: CI checks the Back click reached the hub; the unpack-progress
  test no longer depends on timing.

## Round 44 — the RetroArch cores screen (2026-11-28)

Choices in M54 of [DECISIONS.md](DECISIONS.md).

- A Search box for cores (name or file name), alongside the System filter.
- System is a dropdown: Select opens the list, Select picks, Back cancels.
  Any choice can use it with `picker="yes"`.
- Page Up/Down move a page inside lists, reaching the buttons only from the
  last row.

## Round 43 — the mouse in Manage (2026-11-28)

Choices in M53 of [DECISIONS.md](DECISIONS.md).

- Click a row or button to choose it (a second click confirms), scroll with
  the wheel, and go back with the new "< Back" button at the top left, the
  mouse's side button, or "Back: return" in the hints. Hovering and right
  clicks do nothing.
- Layouts can hide or restyle the Back button (`backButton`, `backText`,
  `closeText`, `backColor`).
- The screenshot driver can click; CI checks that clicking Back goes back.

## Round 42 — confirmations wrap; progress bars (2026-11-28)

Choices in M52 of [DECISIONS.md](DECISIONS.md).

- A button's confirmation question no longer starts with "!" and wraps above
  the buttons instead of being cut off.
- Progress bars on the download screens and in Add games: by bytes while an
  emulator downloads and unpacks, by files while games are copied, and a
  sliding bar where there's no total. Layouts can style them (`progressColor`
  and four more `<form>` attributes).

## Round 41 — test installs copy by kernel copy (2026-11-28)

Choices in M51 of [DECISIONS.md](DECISIONS.md).

- `make_test_install.py` copies to a mounted drive with `shutil.copyfile`.
  Python's read/write copy lost data on large files over the PC's CIFS mount
  every time (round 40's retries couldn't help); the kernel copy gives the
  right bytes. The retries and size check stay.

## Round 40 — the large test install over the PC's drive (2026-11-28)

Choices in M51 of [DECISIONS.md](DECISIONS.md).

- `make_test_install.py` copies a file again when the PC refuses its data for a
  moment (EAGAIN or EBUSY, seen at fsync over CIFS), up to 20 times, 15 seconds
  apart; staging the 108 GB large fixture stopped every few minutes without it.
- The large fixture's TurboGrafx-16 folder is NEC TurboGrafx-16, as on the share;
  the other names were right.

## Round 39 — emulator downloads on Linux and macOS (2026-11-27)

Unit tests: 8,577 → 9,273 checks (Windows CI); Linux and macOS pass too.
Choices in M50 of [DECISIONS.md](DECISIONS.md).

- **Download an emulator works on Linux and macOS** with what each emulator
  publishes: on Linux x86_64 RetroArch, DuckStation, PCSX2, PPSSPP and
  Flycast; on Linux arm64 DuckStation and PPSSPP; on macOS RetroArch,
  DuckStation, PPSSPP and Flycast; RetroArch cores wherever RetroArch is.
  What has no build there says so ("No Linux arm64 build"). MAME stays
  Windows-only.
- Linux AppImages install as single programs; macOS apps unpack from their
  zips with their permissions and in-app links, and RetroArch's macOS disk
  image is opened read-only and its app copied out. Launchers go in
  `launchers.linux` or `launchers.apple`.
- Downloads use libcurl outside Windows.
- **Reviewed before merging** (Claude Fable 5.1, your yes): a crafted archive
  could have written outside the emulator's folder through its own links
  while unpacking; fixed, with the attack as a test. Also fixed: files and
  folders get fixed permissions whatever the umask, a disk image is never
  left mounted, and a few smaller points (M50).

## Round 38 — a larger test install (2026-11-27)

Unit tests unchanged; test-build scripts' tests from 36 to 39. Choices in
M48 of [DECISIONS.md](DECISIONS.md).

- **`large` fixture:** ten cartridge systems from your OneSauce copy with
  their full game lists, logos, box art and stories (no videos), and each
  system's titles-and-years file, staged like a RetroFE root so Add games'
  "Copy titles and years too" finds them. Its checklist sets everything up
  through Manage, downloads included.
- `make_test_install.py` gains `--dry-run` (counts, sizes and missing folders,
  without writing anything), optional lines, and `[appdata]` lines read from
  OneSauce's `appdata\retrofe`.

## Round 37 — Add a launcher opens on Name (2026-11-27)

Unit tests: 8,569 → 8,577 checks (Windows CI). Choice in M47 of
[DECISIONS.md](DECISIONS.md).

- **Add a launcher opens with focus on Name**; Download an emulator stays
  the row above it. Coming back from the download screen, focus is on the
  link again.
- Forms can name the field to focus when they open (`focus="..."`), in both
  of Manage's renderers; the ImGui one now also remembers the focused field
  across screens, as the layout-drawn one does.

## Round 36 — Linux and macOS on every push (2026-11-27)

Unit tests: 8,577 checks (Windows CI), all passing on Linux and macOS too.
Choices in M49 of [DECISIONS.md](DECISIONS.md).

- **CI builds and tests Linux (x86_64, arm64) and macOS on every push**, not
  only for `master`; Windows-first (W4) has ended.
- **macOS builds again:** on `macos-15`, and with Homebrew's SDL2_mixer
  linked (its pkg-config file needs keg-only readline).
- Linux and macOS build errors and failed checks are annotations, readable
  without a GitHub login.

## Round 35 — fewer requests to GitHub (2026-11-27)

Unit tests: 8,556 → 8,569 checks (Windows CI). Choice in M46 of
[DECISIONS.md](DECISIONS.md).

- **Opening Download an emulator reuses versions checked in the last
  hour** instead of asking GitHub again; **Check again** always asks (at
  most once a minute). The screen says when the versions were checked
  ("Versions checked at 14:05.").

## Round 34 — fixes from the review of round 33 (2026-11-27)

Unit tests: 8,526 → 8,556 checks (Windows CI). Choices in M45 of
[DECISIONS.md](DECISIONS.md).

- **Downloads work when RetroFE is in a folder with accented letters**
  (e.g. `C:\Users\José\`); before, installing would have closed RetroFE.
- **An unexpected error during a download shows on the screen** instead of
  closing RetroFE.
- **A download that fails to install is thrown away,** so the next Install
  downloads it again rather than failing the same way.
- **Back, Escape and Stop never freeze the screen:** the screen says
  "Stopping..." until the download has stopped.
- **RetroArch cores list themselves** even when opened while the release
  check is still running.
- **RetroArch's download shows its total and checks free space.**
- **Only GitHub's real rate limit pauses checks** (another refusal, such as
  a proxy's, is shown as an error); each check uses six of GitHub's 60
  requests an hour.
- **An emulator folder you replaced yourself** after removing that emulator
  is no longer overwritten by Install.

## Round 33 — emulator downloads, without the Catalog (2026-11-27)

Unit tests: 7,604 → 8,526 checks (Windows CI). Choices in M44 of
[DECISIONS.md](DECISIONS.md).

- **Download an emulator** is back: the first row of Add a launcher, and a
  link under Add a system's Launcher. It lists RetroArch, MAME, DuckStation,
  PCSX2, PPSSPP and Flycast; each has its own screen with what's installed,
  the newest release, its size and where it comes from, and Install,
  Update and Remove. Installing puts it in `emulators/<name>/`, makes it
  portable where it can, and creates its launcher.
- **RetroArch cores** come from libretro's nightly builds, filtered by
  system; each makes a "RetroArch <core>" launcher.
- **Every install and update asks first** and names where the download
  comes from. GitHub downloads must match GitHub's SHA-256; libretro
  publishes none for RetroArch, which its screen says; cores are checked
  against libretro's CRC-32.
- **Nothing is checked for updates at start:** releases are read when the
  download screen opens. There is still no Catalog, no package sources and
  no self-update.
- Downloads, installs in progress, what each install wrote, and backups
  are kept in `manage/downloads/`.
- PCSX2 is read from GitHub's latest stable release (it publishes a
  pre-release nearly every day); old releases without GitHub checksums no
  longer fill the Warnings row.

## Round 32 — Add games keeps focus where it was (2026-11-27)

Unit tests: 7,601 → 7,604 checks (Windows CI). Choices in M43 of [DECISIONS.md](DECISIONS.md).

- **After choosing the From folder in Add games, focus stays on From.**
  Until now it sometimes jumped to Copy games and sometimes didn't,
  depending on how fast the games were counted, so a second Select could
  either copy or reopen the browser. The rows are now locked only while
  games are being copied, not while they are counted, and a toggle changed
  during the count is kept. "Page down: Copy games" goes on to the copy.
- CI: the first-setup screenshot script now fails the build when a step
  fails, like the bare and Starter scripts. Its first strict run found the
  bug above, which its `# soft-fail` line had hidden as a pass.

## Round 31 — fixes from the review of rounds 25-30 (2026-11-27)

Unit tests: 7,580 → 7,601 checks (Windows CI). Choices in M42 of
[DECISIONS.md](DECISIONS.md).

- **Add games finds titles and years for systems that name their metadata**
  (`metadata.type`), not only those using the folder name.
- **Add games no longer refuses artwork for lack of space it doesn't need,**
  and an odd artwork file name, or one artwork file that can't be copied, no
  longer stops it: the games are copied and the message says what was left.
- **Titles copied by Add games show up even with `metaLock=true`** (the
  packaged setting), and RetroFE no longer re-reads every metadata file at
  each start once one is newer than `retrofe.exe`.
- **Text in mirror mode or a stretched window is as sharp as before round 28.**
- CI: the first-setup script still only warns on a timing failure, but a crash
  in it now fails the build.

## Round 30 — tests check the real code (2026-11-26)

Unit tests: 7,580 checks (Windows CI), unchanged. Choices in M41 of
[DECISIONS.md](DECISIONS.md).

- **No visible change.** RetroFE's configuration loading moved into its own
  file so the first-setup test runs exactly what RetroFE runs; the test's own
  copy had fallen behind. The test-install scripts' network-share path is now
  tested too.

## Round 29 — Add games brings titles and years (2026-11-26)

Unit tests: 7,564 → 7,580 checks (Windows CI). Choices in M40 of
[DECISIONS.md](DECISIONS.md).

- **Games added from another RetroFE install show their titles and years.**
  When the From folder is a system's `roms` folder in another install, Add
  games finds that system's metadata (`meta/hyperlist`, `meta/mamelist`),
  including OneSauce's, which keeps it in `appdata/retrofe` apart from the
  games. A new switch, **Copy titles and years too**, on by default, copies it
  after the games and artwork under this system's name. A different file you
  already have is kept. RetroFE reads the new titles when Manage closes.

## Round 28 — small text stays whole on small screens (2026-11-26)

Unit tests: 7,556 → 7,564 checks (Windows CI). Choices in M39 of
[DECISIONS.md](DECISIONS.md).

- **Thin letters no longer drop out** when the window is half the theme's
  size or smaller (a 960x540 window for Aeon Nox's 1920x1080, or a
  low-resolution cabinet). Home read "Your co ect ons ... Back br ngs you
  here aga n" there; it reads in full now, apostrophes included. RetroFE
  used to draw each font large and shrink it; when the window is smaller
  than the theme, it now draws the font at the size it appears. Nothing
  changes at full size.

## Round 27 — the screenshot checks can fail the build (2026-11-26)

Unit tests unchanged (7,556 checks). Choices in M38 of
[DECISIONS.md](DECISIONS.md).

- **A screenshot script that fails now fails the Windows build**, and the
  test build isn't published from it. Until now a failure was only a
  warning. The bare and Starter scripts have passed every run since round
  23. The first-setup script from round 26 stays a warning for now: a
  `# soft-fail` line at the top of a script marks one that is still
  settling.

## Round 26 — the first setup, done in the real window on CI (2026-11-26)

Unit tests: 7,552 → 7,556 checks (Windows CI); test-build scripts' tests
from 30 to 33. Choices in M37 of [DECISIONS.md](DECISIONS.md).

- **A third screenshot script does the first setup with the keyboard**, in
  the real `retrofe.exe` on the CI runner: Manage opens by itself, adds a
  RetroArch launcher for the NES core (choosing `retroarch.exe` and the core
  in the browser), adds the NES system with the name and extensions the core
  suggests, adds its games with their artwork, closes Manage, and starts a
  game from Browse through the stand-in RetroArch. 29 screenshots, one per
  step. Until now only the first-setup unit test did this, through Manage's
  code without its screens.
- **The browser no longer jumps to `C:\` when it opens.** Its list of places
  fills in two steps, and the selection followed the drive instead of
  staying on RetroFE's folder at the top. Now it stays on the top row until
  you move.

## Round 25 — Add games brings the artwork (2026-11-26)

Unit tests: 7,539 → 7,552 checks (Windows CI). Choices in M36 of
[DECISIONS.md](DECISIONS.md).

- **Copy artwork too.** When the folder you add games from has
  `medium_artwork` or `system_artwork` beside it (how RetroFE and OneSauce
  lay out a system), Add games offers to copy the artwork as well, and it's
  on. Each game's pictures, videos and stories come along, folders of
  pictures included, plus the system's own art. They go where RetroFE reads
  that system's artwork, and files already there are treated as for games.
- The Starter checklist no longer has you copy artwork by hand, and the
  first-setup test checks the copied artwork on the Media screens.

## Round 24 — review fixes for rounds 22–23 (2026-11-25)

Unit tests: 7,532 → 7,539 checks (Windows CI); test-build scripts' tests
from 28 to 30. An outside review of rounds 22 and 23 found these; choices in
M35 of [DECISIONS.md](DECISIONS.md).

- **Windows: no "It didn't start" for a game that did.** A program started
  some other way (a shortcut, a `steam://` link) can leave RetroFE nothing to
  wait for; Browse showed the failure message for it. Now it shows only when
  the program really didn't start, as M33 meant.
- **Opening Manage no longer throws away a library read in progress.** Since
  round 23 any new request discarded the read; now only an edit does.
  Manage's screens also tell the library about an edit before updating their
  own lists, closing the last small gap where an old read could undo it.
- **The screenshot check is stricter:** a crash while RetroFE closes and a
  black screenshot after the first frame now fail the script, and round 22's
  message is checked on screen (the area where it appears must change), not
  only in the log.
- **Publishing the screenshots can't fail the build** or stop the test build
  from being published, and nothing is published from a cancelled run.
- **`-createconfig` writes the real renderer default**, `direct3d11`.

## Round 23 — Windows CI runs the real program and takes screenshots (2026-11-25)

Unit tests: 7,517 → 7,532 checks (Windows CI), and the test-build scripts'
tests from 12 to 28. Choices in M34 of [DECISIONS.md](DECISIONS.md).

- **Screenshots from every Windows CI run.** `Scripts/test-build/screens`
  starts `retrofe.exe` in a window on the runner, presses keys in it as a
  keyboard would, and takes a screenshot after each step. Two scripts so far:
  - a bare install: the first start in Manage's hub, its first two screens,
    the empty Browse page and Settings;
  - the install the first-setup test leaves behind: Home, the NES list, a
    game started through the fake RetroArch (the command it got is checked),
    and a listed game whose file is missing, showing round 22's message.

  The pictures are published as `screens-<commit>.zip` on the `ci-screens`
  pre-release, so they can be checked without the PC ([CI.md](CI.md)).
- **RetroFE no longer crashes at start without an OpenGL driver** (a virtual
  machine, some Remote Desktop sessions, Windows' basic display driver, the
  CI runner). Its window asked for OpenGL although Windows draws with
  Direct3D 11; it now does only when an OpenGL renderer is chosen
  (`SDLRenderDriver`). Linux and macOS are unchanged. GLOBAL_SETTINGS.md now
  gives the right default, `direct3d11`.
- **A launcher deleted in Manage no longer comes back in the list for a
  moment.** CI caught it once: when an edit arrived while the library was
  being re-read, that read was still shown though it could predate the edit.
  Now it is thrown away and read again; only a read no edit interrupted is
  shown (LB10 revised).

## Round 22 — a game that doesn't start from Browse says why (2026-11-25)

Unit tests: 7,508 → 7,517 checks (Windows CI). Choices in M33 of
[DECISIONS.md](DECISIONS.md).

- **A game started from a Browse page that doesn't start shows why** at the
  bottom of the screen for eight seconds, e.g. "It couldn't start: Contra's
  file isn't in ...\roms." Opening Manage or starting another game clears it.
  Before, the reason was only in `log.txt`. Attract mode still only logs it.
  Manage's **Start this game** is unchanged.
- The message is drawn in Manage's style over the page, takes no input and
  leaves a hidden mouse pointer hidden.

## Round 21 — a missing game file is said, not launched; review fixes (2026-11-25)

Unit tests: 7,500 → 7,508 checks (Windows CI), and the test-build scripts'
tests from 6 to 12. Choices in M32 of [DECISIONS.md](DECISIONS.md).

- **A game whose file is missing doesn't start** when its launcher needs the
  file (`%ITEM_FILEPATH%` or `%ITEM_FILENAME%`). Manage's **Start this game**
  says "It couldn't start: <game>'s file isn't in <folder>." From Browse
  nothing starts, and the same text is in `log.txt`. Launchers that go by
  the game's name (MAME with its own ROM path, scripts) start as before.
- **Fixes from Claude Fable's review of rounds 19 and 20:**
  - `make_test_install.py --reset` checks it can rebuild before moving the
    install away, and puts the original back if the deploy fails.
  - `--path` must exist and can't overlap the OneSauce share.
  - The Add games folders are printed as the PC sees them.
  - The file list is checked more strictly.
  - A deploy that couldn't update an install now says so and fails.
  - Two tests that couldn't fail now can.
  - The docs give the right count (32 Starter games) and describe CI's
    triggers.

## Round 20 — the first setup, tested automatically (2026-11-25)

Unit tests: 7,227 → 7,500 checks (Windows CI). Choices in M31 of
[DECISIONS.md](DECISIONS.md).

- **The Starter checklist now runs in CI** (`FirstSetupTests`), steps 2 to 6,
  from an empty RetroFE folder:
  - three RetroArch launchers, and three systems with the names and
    extensions suggested from each core's info file;
  - Add games for the 32 Starter games (12, 10 and 10, then "already there");
  - Browse's lists and a search for every game's exact name;
  - five games started, with the command RetroFE builds, through a fake RetroArch that records what
    it was given;
  - the artwork on the Media screens.
- **What stays on the PC:** real RetroArch and cores, how it looks,
  controllers and fullscreen.
- **The launch command is its own piece:** RetroFE works out a game's
  program, arguments and folder, and the Windows command line, in
  `Execute/LaunchCommand`, so the tests run the same code. Launching
  doesn't change.

## Round 19 — test installs: a first setup from your OneSauce copy (2026-11-23)

Unit tests: 7,181 → 7,227 checks (Windows CI), plus the test-build scripts'
own tests. Choices in M30 of [DECISIONS.md](DECISIONS.md).

- **Test installs side by side** on the PC's test drive, each its own
  RetroFE folder: `RetroFE-Bare` (nothing set up) and the new
  `RetroFE-Starter`. Deploys now update every `RetroFE-*` install.
- **The Starter set:** 32 NES, Genesis and MAME games with their artwork
  (about 97 MB), copied from your OneSauce share into
  `fixtures\starter\` on the test drive. They were picked for awkward
  names, extra file extensions, a game in a subfolder, missing artwork,
  artwork named by title, and a clone whose artwork is its parent's.
  `make_test_install.py --fixtures starter --reset` starts over, moving the
  old install into `backups\`. Only the file list is in the repo
  (`Scripts/test-build/fixtures/starter.txt`), never ROMs or artwork.
- **A checklist** in [Scripts/test-build/README.md](../Scripts/test-build/README.md)
  takes you through the first setup on the PC: RetroArch and three cores,
  launchers, systems, Add games, artwork.
- **CI runs Add games over empty stand-ins** named like the Starter set's
  games, and runs the test-build scripts' tests.

## Round 18 — no Catalog: the basics, set up by hand (2026-11-22)

Unit tests: 8,465 → 7,181 checks (Windows CI; the Catalog's own tests went
with it). Choices in M29 of [DECISIONS.md](DECISIONS.md).

- **The Catalog is gone,** with emulator and core downloads and RetroFE's
  self-update: no Sources or package screens, no Download or "Check for
  updates" buttons, no update check at start, no `catalogPath`. Home is
  Settings, Manage, Browse. About 28,500 lines removed, including the 7z
  and JSON libraries only the Catalog used. The code is kept in git (tag
  `catalog-last`) for a later phase.
- **Set up from scratch by hand:** add a launcher by choosing the emulator
  you installed (RetroArch: choose its core), then a system, then games.
- **Add a system still fills in the name and extensions,** from the
  emulator's program (MAME, DuckStation, PCSX2, PPSSPP, Flycast) or, for
  RetroArch, from the core's file in RetroArch's `info` folder; nothing is
  downloaded. Names RetroArch writes with a slash ("Game Boy/Game Boy
  Color") become valid system names.
- "Catalog" is an ordinary collection name now.

## Round 17 — the mouse stays yours, on any monitor (2026-11-02)

Unit tests: 8,426 → 8,465 checks (Windows CI). Choices in M28 of
[DECISIONS.md](DECISIONS.md).

- **In a window RetroFE leaves the mouse alone:** it never holds the pointer
  inside its window (even with Capture mouse on) and never moves it, not at
  startup, after a game or at exit.
- **Fullscreen:** Capture mouse still keeps the pointer on RetroFE's screen,
  and RetroFE still tucks it into the corner, but only when the pointer is
  already on that screen; one on another monitor stays where it is.
- **Settings > Display > Monitor** picks the monitor RetroFE opens on
  ("1: 2560 x 1440 (main)"...). If it's gone at the next start, RetroFE uses
  the first monitor instead of failing. Capture mouse is greyed out unless
  Fullscreen is on.

## Round 16 — the theme editor, as in One Saucier v0.6.0 (2026-10-31)

Unit tests: 8,317 → 8,426 checks (Windows CI). Choices in M27 of
[DECISIONS.md](DECISIONS.md).

- **Four tiles:** THEME and CANVAS on the left, THEME PROPERTIES and WIDGET
  PROPERTIES on the right, with Save / Use this theme / Close below; a
  portrait theme gets the vertical arrangement (properties side by side
  under the canvas).
- **A Collection dropdown** in the THEME tile shows the menu tree: Top
  Level, folding chevrons, "Not in a menu", and bright rows for the
  collections the current template covers. Picking one previews it and
  edits the page it gets; < Prev Item / Next Item > step its games.
- **Template for "...":** a collection's template is chosen there (Create
  new, Default, Menus, or a named one), with "Also apply to the
  collections under ..." for a whole branch. The Pages list and
  Collections panel are gone.
- **Add Widget** groups widgets as One Saucier does (Game Media, Wheels,
  Game Metadata, System Artwork, Other Artwork, Other Text, Collection),
  with a preview and description; the canvas header has < Prev Widget /
  Next Widget > and Delete Widget. One scrolling menu per page.

## Round 15 — a system and its games, from a launcher (2026-10-29)

Unit tests: 8,224 → 8,317 checks (Windows CI). Choices in M26 of
[DECISIONS.md](DECISIONS.md).

- **Add a system starts from the launcher:** a Left/Right choice of every
  launcher, with **Download an emulator** right under it (coming back, the
  new launcher is selected). Name and Extensions are suggested from the
  chosen RetroArch core or emulator, without overwriting what you typed.
- **The games folder is optional:** left empty, it's `collections\<Name>\roms`
  (or `<baseItemPath>\<Name>`), made when you add the system.
- **Programs inside the install** are written as `%RETROFE_PATH%\...`, so a
  moved install keeps working.
- **Add games:** a system's screen (and the hub, for an empty first system)
  copies your game files from a folder you pick into its games folder:
  only files matching its extensions, plus the files a `.cue`, `.gdi` or
  `.m3u` refers to, after a free-space check, with progress and Stop.
  Games already there are skipped, never overwritten; your files are never
  moved or deleted. "Use this folder instead" points the system at the
  folder without copying.

## Round 14 — set up from nothing: launchers and emulator downloads (2026-10-29)

Unit tests: 7,728 → 8,224 checks (Windows CI). Choices in M25 and C2 of
[DECISIONS.md](DECISIONS.md); the folder spec is [FOLDERS.md](FOLDERS.md).

- **Launchers first.** Manage says "Launchers" again. On a bare install
  the hub offers "Add your first launcher/emulator" above "Add your first
  system", and comes back to "Add your first system" once a launcher exists.
- **Download an emulator.** Add a launcher starts with it: after one "I
  trust these downloads", it lists RetroArch, MAME, DuckStation, PCSX2,
  PPSSPP and Flycast with their versions. Install puts the emulator in
  `emulators\<name>`, makes it portable where it can be, and creates its
  launcher; Update and Remove work like any Catalog package.
- **RetroArch cores.** With RetroArch installed, a Cores screen (filtered
  by system) installs libretro's cores, each checked against libretro's
  list and given a launcher such as "RetroArch Genesis Plus GX". Nightly
  core updates show only there.
- **7-Zip archives** (and MAME's self-extracting ones) are read, for
  emulator downloads.
- **The mouse isn't captured** unless Settings' new "Capture mouse" is on.
- **A launcher named by a system's settings counts as used** even before
  the system has games, so Delete launcher doesn't remove it.
- **Test builds:** each passing CI run on `feature/management-ui` is
  published as the `management-ui-latest` pre-release and copied to the PC
  ([Scripts/test-build](../Scripts/test-build/README.md)).

## Round 13 — fifth QA pass, back from a game (2026-10-28)

Unit tests: 7,571 → 7,728 checks (Windows CI). Fixes from
[QA-ROUND12.md](QA-ROUND12.md), the fifth QA pass (done by reading the
code); choices in M24 of [DECISIONS.md](DECISIONS.md).

- **Back from a game, the same screens.** After "Start this game", Manage
  comes back where you were: the screens you came through and your Games
  search. It falls back to the game's screen if something has gone. After
  a reload it says "Getting your screens back..." while the library is
  read; pressing something first keeps you where you are.
- **Letter jump out of the box:** letter up/down are on the pad's triggers
  and on M/N (as upstream), so every list can jump by first letter.
- **Hints and focus:** the green "Page down: Save" hint only names a form's
  main action (a new `primary="yes"` button attribute), so typing a source
  name no longer offers "Check for updates". After Hide, focus goes back to
  the list rather than onto "Show this game again". When the hint row is
  full, the least useful hints go first, and a button's reason for not
  running is cut to fit rather than dropped.
- **Smaller fixes:** Page Up/Down page screens of notes; Settings says which
  display changes apply on Save and which at the next start; Menus pins
  its actions and says **Delete this menu**; the keyboard's hint mentions
  Done; a captured input lights the Save hint; stale wording fixed in the
  docs.

## Round 12 — the design review, built (2026-10-28)

Unit tests: 6,749 → 7,571 checks (Windows CI, which also runs the
Catalog's HTTP tests). Parcels A–J of [UX-REVIEW.md](UX-REVIEW.md); its
choices are M22 and this round's are M23 in [DECISIONS.md](DECISIONS.md).

- **A file and folder browser for every path field**, driven by the
  controller: starting places (the field's folder, RetroFE's folder,
  recent picks, Downloads and Desktop, drives), folders with what they
  hold ("212 files matching zip"), thumbnails, search and letter jump. It
  keeps a path relative to RetroFE's folder when it was. "Browse with
  Windows…" appears only after a real mouse click in Manage. Slow or
  missing drives never hold up the screen.
- **Pinned actions and a help panel.** Save and the other actions stay at
  the bottom of the panel; Page Down (the right shoulder on a bare
  install) jumps there and Page Up back. In Aeon Nox, Manage is two panes:
  the list on the left, help and art for the focused row on the right;
  long intro notes moved there. A green "Page Down: Save" hint appears
  after an edit; why a button can't run shows when it's focused.
- **Easier to read.** Larger form text in Aeon Nox; statuses in warning,
  error and OK colours ("Won't start", "isn't installed", "Missing"). A
  bare install opens in a window as large as fits the screen (`auto`).
- **Changes waiting.** Every Manage screen shows how many saved changes
  apply when you close Manage, and the Manage hub has **Apply changes
  now**. Catalog installs count too and apply when Manage closes.
- **First run and Home.** Home lands on Browse after a reload when there's
  something to browse, and on Manage on first run; short wheels show each
  entry once. After an action, focus goes somewhere sensible (Install →
  Back to the Catalog, Hide → the previous link).
- **Sections.** Games: results straight after Search, one Filters screen,
  letter jump, "Add a launcher called…" when a game can't start, a
  Favourite toggle, Media grouped Shown/Missing, Genre/Players/Rating
  chosen from the system's values. Systems, Menus, Emulators and Themes
  tidied (one Launcher row, Delete under Actions, Check splits Problems
  from Notes, theme preview pictures). One vocabulary: Save, Undo changes,
  Put back the original, Saved in. Settings says "Theme" and offers screen
  sizes.
- **On-screen keyboard:** a path row (`. / \ : - _`), cursor keys, Home and
  End; letter up/down move the cursor; it starts on the key last typed.
- **Fixes:** a Manage save on Windows could fail if the library was being
  re-read at that moment (files are now replaced with a rename that works
  while they're open); screens with only notes scroll with a controller.
- CI repeats Windows build errors, failing checks and the check count as
  annotations, readable without a GitHub login.

## Round 11 — leaving warnings, neutral messages, design review (2026-10-24)

Unit tests: 6,718 → 6,749 checks.

- **A warning per way of leaving.** With unsaved changes, the warning
  remembers how you tried to leave (Back, closing Manage with F10/Close or
  a game launch, closing the window). Leaving the same way again drops the
  changes; another way warns again first, so closing the window after a
  Back warning no longer quits at once. Moving on, or any action or link,
  starts the warning over.
- **Neutral messages for "nothing happened".** Cancel, undo, "already
  there" and edits that wrote nothing are drawn in a plain colour (the new
  `infoColor` form attribute) instead of the success colour; the theme and
  layout editors do the same.
- **Fixes:** saving a launcher with the same settings, or adding a playlist
  a cyclePlaylist already lists, writes nothing and no longer marks the
  library changed (no reload when Manage closes); a favourite that's
  already there says so.
- **Design review** of Home, Catalog, Settings and Manage:
  [UX-REVIEW.md](UX-REVIEW.md), with press counts for ten common tasks and
  ten parcels of changes (A–J). Its decisions are M22 in
  [DECISIONS.md](DECISIONS.md); round 12 builds them.

## After round 10 — your answers (2026-10-24)

- The upstream-style package's `settings.conf` now uses Aeon Nox (L7).
- Development is Windows-first (W4): CI runs Linux and macOS only for
  `master` and by hand.
- Things to check on a real setup are tracked in [VERIFY.md](VERIFY.md).

## Round 10 — media folders in Manage, fourth QA (2026-10-24)

Unit tests: 6,540 → 6,718 checks (also run on Linux in WSL; CI is green on
all four platforms again).

- **Media folders in Manage.** Games, Systems/Videos and Menus media screens
  show a slot kept as a folder of files ("a folder of 9 files, one shown at
  random") and list its files: add one, take one out, keep only one, or
  clear the folder, all backed up and undone by "Put back the original".
  Replace puts a file beside the folder (where it wins) and Clear never
  removes a folder. Menu lists use media folders too, and folder art counts
  as present.
- **Fixes:** files added or removed in Manage show after RetroFE reloads
  instead of after a restart; "Put back the original" is offered only while
  the file differs; Linux/macOS CI failures in the emulator tests (a test
  fixture with Windows line endings) fixed.
- **Fourth QA pass** on both test installs: report in
  [QA-ROUND10.md](QA-ROUND10.md). Nothing high or medium; RetroFE starts on
  OneSauce's own controls.conf with no warnings. Fixed: two Settings →
  Controls wordings, and a blank `quit =` (the kiosk setting) no longer
  warns at every start.

## Round 9 — media folders, window close, editor polish (2026-10-24)

Unit tests: 6,329 → 6,540 checks.

- **Media folders (OnesaUCE).** When a collection or theme keeps its art or
  video as a folder of files instead of one file (52 OneSauce collections do
  for their menu video), RetroFE now plays one picked at random, keeps it
  while you scroll between entries that use the same folder, and moves to
  the next with removePlaylist (Cafe80s's "B: play different video"). A file
  beside the folder still wins; a game's own ROM folder is never used this
  way.
- **Closing the window quits RetroFE** (it did nothing before, as upstream),
  asking about unsaved changes first when Manage is open; ignored in kiosk
  mode and when `quit =` is blank. Quitting during the splash now waits for
  start-up to finish instead of tearing it down.
- **`--theme-check` on OnesaUCE themes** lists names RetroFE harmlessly
  ignores on a separate line instead of as problems (Cafe80s: 512 → 4).
- **Theme editor polish.** Align and space-out run on the 4:3 page with its
  own positions; duplicate, delete, add and animation edits reach the 4:3
  page too, only where the element surely matches; "All N at once" edits one
  attribute on every selected element; guides line up a dragged element with
  others' edges and centres (Alt turns them off); editor scripts wait for the
  preview instead of needing `wait` lines.
- Each missing sound is warned about once.

## Round 8 — controls, third QA (2026-10-24)

Unit tests: 6,103 → 6,329 checks.

- **Game-controller names in controls.conf.** `joyA`, `joyDPUp`,
  `joyLeftY-`, `joyRightTrigger` and the rest of SDL's controller names now
  work beside the old joystick, keyboard and mouse names, so RetroFE starts on
  OneSauce's controls.conf without a remap. An input RetroFE doesn't know is
  skipped with a warning instead of stopping RetroFE; pads plugged in while
  it runs work. A bare install gives Select/Back to Controller A/B, and to
  buttons 0/1 on joysticks SDL has no controller mapping for (arcade USB
  encoders), so one button never acts as both.
- **Settings → Controls.** Every control with its inputs; add one by
  pressing it (hold any input two seconds to cancel), remove one, put back
  the default. It warns when an input already belongs to another control
  (including the same button under another name on the pads connected now),
  and won't save without inputs for Up, Down, Select and Back. Saving writes
  only that line to the file the value comes from, with a backup, and the new
  controls work straight away.
- **Third QA pass** on copies of the OnesaUCE data, including one in
  OneSauce's real folder layout: report in [QA-ROUND8.md](QA-ROUND8.md).
  Fixed: Settings' Layout list offered folders RetroFE can't start with (and
  sorted by case); a `cmd.exe` launcher's working folder was described
  wrongly; a pageless theme folder showed the editor's note.

## Round 7 — launchers and saves, editor groups, OnesaUCE themes (2026-10-24)

Unit tests: 5,473 → 6,103 checks.

- **Edit launchers in place.** An emulator's screen gets Edit (program,
  arguments, working folder, restart), changing only the edited lines, with
  the systems and games it reaches and "Put back the original". Global
  launchers can be renamed: every reference is rewritten after a preview,
  all or nothing. A launcher that runs RetroArch links to its core-wide
  RetroArch settings.
- **Saves for RetroArch games.** A game's Saves screen lists its save files
  and states (found the way RetroArch names and sorts them), with Back up
  now, Restore (the current files are backed up first) and Delete. Backups
  are kept under `manage/saves/`.
- **Theme editors: several at once.** Ctrl/Shift-click, a marquee or Ctrl+A
  (Select held plus a direction with a controller); move, nudge, align,
  space out, duplicate or delete them together, one undo step each. Resize
  from any handle with a controller; lists scroll to what's picked.
- **Both page shapes at once.** In the layout editor, "Also apply to layout
  4x3.xml" copies each edit to the matching element on the 4:3 page, scaled
  to its size (wheel items paired by their place from the selected one);
  undo and save cover both. "Where animations end" works for any event.
- **OnesaUCE themes** ([ONESAUCE-COMPAT.md](ONESAUCE-COMPAT.md) has the
  survey): `layout.lua` pages (read without running Lua, so OnesaUCE's Aeon
  Nox draws instead of exiting), `transform` (video and art on angled
  screens), `layout_preferred`, `<scrollingText>`, image `textFormat`,
  `%RETROFE_PATH%` in path settings and `baseLayoutPath`, which Manage's
  theme screens, the library and Catalog theme installs now follow too.
  Base paths set in `settings1..15.conf` are no longer ignored.

## Round 6 — controller editing, RetroArch settings, second QA (2026-10-24)

Unit tests: 4,966 → 5,473 checks.

- **The theme editors work with a controller.** Both the widget editor and
  the layout editor can be used with only RetroFE's mapped controls: move
  between panels and the canvas, pick the nearest element in a direction,
  move and resize (holding a direction goes faster), step numbers and
  choices, type on an on-screen keyboard drawn in the editor, and use every
  dialog (Add widget/element, file chooser, Unsaved changes). Mouse and
  keyboard still work.
- **RetroArch settings in Manage.** A game whose launcher runs RetroArch gets
  a RetroArch link: eight common settings (aspect ratio, smoothing, shader,
  overlay, integer scaling, run-ahead, volume, auto save/load state), core
  options and controls, each "Default (…)" or a fixed choice, written to the
  game's own RetroArch files with only what differs; "Use the system's
  settings" removes them. A system gets the same screens for the whole core,
  with which systems they reach. Every file is backed up before the first
  change.
- **Second QA pass** on a copy of the OnesaUCE data: report in
  [QA-ROUND6.md](QA-ROUND6.md). Fixed: launchers with a bare program name
  (`cmd.exe`) never started and still recorded 40 s of play; short lists
  (fewer items than the menu's selected slot) opened on the wrong item; a
  failed launch counted as a play; Aeon Nox's video pages failed the theme
  check; false warnings on an empty root and for quick programs; "Played:
  Never" next to a time played now says why plays aren't counted.
- **CI runs the tests everywhere.** GitHub Actions builds and runs the unit
  tests on Windows, Linux x86_64, Linux arm64 and macOS for `master`,
  `feature/**` and `ci/**` (details in [CI.md](CI.md)). The macOS app is now
  built with CMake (the Xcode project lacked all the fork's code) as a
  universal, signed bundle that's checked to load nothing from outside it.
  The Windows GStreamer install (Chocolatey's package was taken down) now
  unpacks GStreamer 1.24.13's installer, checked against its published
  SHA-256, in the release workflow too. Two tests that only failed with
  GCC/Clang were fixed.

## Round 5 — videos in RetroFE, layout editor additions, clean logs (2026-10-23)

Unit tests: 4,430 → 4,966 checks.

- **Video collections play in RetroFE.** Selecting a video opens a full-screen
  player page (Select pauses, Left/Right previous/next, Up/Down seek, Back to
  the list on the same video; the next one starts when one ends). A video
  collection's list previews each video. New video collections play here by
  default (`play = here` in info.conf); existing ones keep their external
  player. Built-in and Aeon Nox pages (`collections/_videos/`, 4:3 too).
- **Layout editor:** add new elements from a palette (images, videos, text,
  game art and text, menus…), edit and copy animations, play an event on the
  preview, and see where an element's start animation leaves it.
- **Clean logs:** a normal start on OnesaUCE-shaped data no longer logs dozens
  of false errors (menus without settings, missing hiscore tools, the DPI
  hint, optional layout pages); real problems still warn.
- **Fixes:** a video reselected with the same file keeps playing instead of
  restarting (an upstream change had broken this); `<animate>` with an empty
  `from`/`to` no longer reads past the end of the value; hidden games keep
  their titles and metadata in Manage; "Back from" names the game's title.

## Round 4 — editing hand-made themes (2026-10-23)

- **Layout editor for hand-made themes.** Edit on Aeon Nox (or any theme not
  made with the widget editor) opens its pages — main and 4:3 layouts,
  splash, collection pages, `_menu`, form pages — previewed as RetroFE builds
  them. Select, move, resize and nudge elements and menu items, edit any
  attribute, duplicate or delete elements. Saving changes only the values you
  edited; the original is kept and can be put back (decision M10).
- Unit tests: 4,189 → 4,430 checks.

## Round 3 — editing extras, theme templates, QA, Linux (2026-10-23)

Unit tests: 3,879 → 4,189 checks; also built and run on Linux (WSL,
g++ 13).

- **Multi-line text fields** (`multiline="yes"`): a game's description is
  edited as real lines (Enter for a new line, Ctrl+Enter to keep; the
  on-screen keyboard gains New line and cursor keys).
- **Start this game** from its Manage screen: Manage closes (reloading first
  if changes are waiting), the game runs as from its page, and Manage
  reopens on it afterwards. Refused while a Catalog install runs.
- **Hide / show a game** (its system's exclude list), with an "Only hidden
  games" search; **play count and time played** on the game screen.
- **Theme editor:** collection templates (create, copy, rename, assign,
  apply to a whole menu branch), a file chooser for images, videos and fonts,
  the theme's font and sounds, splash text, and highlighted text wheels.
- **Engine fixes:** a layout `<menu>` without `<itemDefaults>` no longer
  crashes RetroFE; a vertical menu of zero-height items no longer hangs it; a
  page made only of a menu now draws.
- **QA on a copy of the OnesaUCE data** (146 collections, 6,467 games):
  report in [QA-ROUND3.md](QA-ROUND3.md). Fixed: a bare install's first
  system now writes settings.conf (Manage stopped reopening at every start);
  Settings warns before discarding changes; Back after adding a system or
  menu returns to the list; duplicated launchers keep "restarts RetroFE";
  bare program names such as `cmd.exe` are found on the system path, and
  `cmd /c` commands keep their quotes; a settings.conf written meanwhile by
  another screen is never overwritten.
- **Linux:** fixed a use-after-free in the Catalog's GitHub check and a log
  message that printed 1/0; tests made platform-aware.

## Round 2 — the Manage screens (2026-10-23)

Six agents in parallel, each followed by a Fable adversarial review and
fixes. Unit tests: 2,766 → 3,879 checks.

- **Games.** Search every game (by system, merged collection or menu; "only
  without metadata"), with thumbnails. A game's screen links to: Metadata
  (edit nine fields, each back to the shipped value), Launcher (a per-game
  launcher or the system's), Media (every art/video/text slot: own file,
  fallback or missing; replace, clear, put back), Playlists and collections
  (favourite per page, playlists, merged collections) and Description.
- **Systems and Videos.** Search, details, settings (extensions, sort,
  missing items, metadata type), default launcher (keeps alternatives),
  info, artwork, playlists (create, rename, delete, entries; points out
  playlists RetroFE won't show because of `cyclePlaylist`), "Check this
  system" warnings, add a system or a video collection, delete an empty one.
- **Menus.** The menu tree from Browse down with loops, missing and
  wrong-case entries flagged; reorder, add and remove entries; a merged
  collection's sources; info and artwork; new menu, new merged collection,
  delete (entries move up).
- **Emulators.** Every launcher (global, per collection, local) with what
  uses it and names used but not defined; add a launcher with presets
  (game file, RetroArch core, MAME), duplicate, delete unused ones.
- **Themes and the theme editor.** Installed layouts with their facts; use
  a theme, new, duplicate, delete (editor-made). The editor (ImGui) previews
  the page RetroFE builds, with select, move, resize and snap, an Add widget
  dialog, properties, undo/redo and save. `retrofe --theme-check <layout>`
  checks a theme from the command line.
- **Form rendering.** Long text ends in "..." instead of losing letters;
  pictures refresh after a replace; focus never jumps onto a file field;
  new `<form>` styling attributes, used by Aeon Nox (blue headers,
  separators, green/red messages, a tint on buttons awaiting confirmation).
- **Tests run in their own folders**, so several test runs (one per agent)
  no longer delete each other's files.

## Round 1 — foundations (2026-10-23)

Five agents in parallel, each followed by a Fable adversarial review and a
round of fixes before merging. Unit tests: 327 → 2,766 checks.

- **Aeon Nox is the default layout.** The official copy from RetroFE's
  original repository, adapted: a games page, a systems page for every menu
  (new theme-wide `collections/_menu/` page, decision L5), Home and Catalog
  pages with drawn logos and icons, styled Settings/Manage/Catalog screens and
  on-screen keyboard, and 4:3 versions of everything (screens now follow the
  layout variant, L6). Fonts with missing or non-redistributable licences were
  replaced; NOTICE.txt records provenance (open questions in L4).
- **Manage hub and form foundation.** Screens stack (Back returns with the
  selection kept); entity sections plug in as providers in their own folders;
  new form elements: `results` (searchable lists with thumbnails), `link`,
  `value`, `image`, live text; confirm-before-acting buttons; unsaved-changes
  warnings; a deferred reload when leaving Manage. The hub lists Games,
  Menus, Systems, Videos, Emulators and Themes (placeholders until round 2).
- **Library.** A shared index of collections, menus, systems, games,
  metadata, launchers, media and layouts, built off the UI thread (30,000
  games on the OnesaUCE test data in about half a second warm), with search,
  media and launcher resolution the way RetroFE does it, and validated,
  backed-up writes (metadata edits go to a per-user override layer, M6).
  OnesaUCE compatibility: `media.basePath`, comma launcher lists (first one
  wins) and `list.includeFile`/`excludeFile` are now honoured by RetroFE too.
- **Catalog: RetroFE from GitHub.** A `github` source type, a one-step "Add
  RetroFE from GitHub", and self-update: verified download (a checksum is
  required), backup, journaled swap of the program folder with recovery at
  the next start, restart. A release workflow builds and publishes when a
  version tag is pushed (not run yet — C1).
- **Theme editor core.** One Saucier's project model, 35 widgets (adapted to
  this engine), generator, layout checker and in-theme storage, ported with
  tests (also checked on Linux with g++).

## Before the rounds (branch `feature/management-ui`)

- **Bare boot.** RetroFE starts with nothing but its executable: built-in
  settings, controls, layout and font apply when files are missing.
- **Home menu.** Catalog, Settings, Manage and Browse; Browse opens the usual
  top menu. On by default for bare installs.
- **Forms.** Settings and Manage are XML forms bound to settings and other
  values, drawn as layout pages (`<form>` element) and driven by RetroFE's
  controls; an on-screen keyboard page (`<keyboard>`) for text.
- **Catalog.** Sources (an index file on the web or disk, or a folder of zip
  packages), package list and details, background installs with resume,
  verification, staged installs, manifests, backups and removal; hardened after
  an adversarial review (journaled installs with rollback, protected folders,
  no executables, Windows device names refused, same-source updates).
