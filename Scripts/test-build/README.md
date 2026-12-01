# Test builds on the Windows PC

Each passing Windows CI run on `feature/management-ui` publishes the `management-ui-latest` pre-release ([docs/CI.md](../../docs/CI.md)). Each install below is its own RetroFE root, with its own settings and data. `RetroFE-Bare` is empty for first-run testing; `RetroFE-Starter` is a small first setup replayed by hand. `RetroFE-Large` exercises full game lists and metadata.

```
\\JOHN-DESKTOP\retrofe\
├── RetroFE-Bare\retrofe\retrofe.exe
├── RetroFE-Starter\retrofe\retrofe.exe
├── RetroFE-Large\retrofe\retrofe.exe
├── fixtures\starter\<System>\roms\
├── fixtures\large\collections\<System>\roms\
├── fixtures\large\meta\hyperlist\<System>.xml
├── builds\<date>-<commit>\
└── backups\
```

`deploy_test_build.py` downloads the latest build, verifies its SHA-256 and keeps it under `builds`. It updates every top-level `RetroFE-*` install with `retrofe\retrofe.exe` or a `retrofe-root.txt` marker, sorted by name; if none exists it creates `RetroFE-Bare`. Use `--install NAME` (repeatable) to choose installs. A new install gets RetroFE's DLLs and fonts; later deployments copy over the executable and layout, leaving the rest alone. If RetroFE is running, close it and retry. `BUILD.txt` identifies the installed build.

```sh
python3 Scripts/test-build/deploy_test_build.py --path /mnt/remotes/JOHN-DESKTOP_retrofe
python3 Scripts/test-build/make_test_install.py --fixtures starter --path /mnt/remotes/JOHN-DESKTOP_retrofe
python3 Scripts/test-build/make_test_install.py --fixtures starter --reset --path /mnt/remotes/JOHN-DESKTOP_retrofe
```

Both scripts can use SMB instead of `--path`, with `--host`, `--share` and `--credentials` (the default credentials file contains the user name and password on separate lines). SMB needs the optional `smbprotocol` package. The fixture script prints the folders to choose in Manage. `--install NAME` selects another install; without `--reset` an existing install is left alone. Reset moves the whole install into `backups` before creating a fresh install, including any RetroArch installed in its `emulators` folder in checklist step 1; move it back or install it again. If deployment fails, the original is restored and the partial install is kept in `backups` with a `-failed` suffix. `--onesauce DIR` selects the OneSauce root; `--source DIR`, `--appdata DIR`, and `--base-assets DIR` override its collections, appdata/retrofe, and base_assets folders respectively. The OneSauce share is read-only: the script only reads it. `--path` must already be a folder and cannot overlap any source folder (including through symlinks). `--pc` selects the PC name in printed From paths (default `JOHN-DESKTOP`). The default install name cannot be `RetroFE-Bare`; select it explicitly with `--install RetroFE-Bare` if intended.

Fixture manifests in `fixtures/<name>.txt` contain one path per line, relative to collections by default. `[collections]`, `[appdata]`, and `[base_assets]` select the source folder; a header such as `[collections => collections/]` adds a target prefix. A line ending in ` ?` is optional and is reported if missing. Blank lines and `#` comments are ignored. A trailing `/` copies a whole folder recursively; `source => target` stages it at another relative path. File and folder targets must match their source type; overlapping folder targets and Windows-invalid paths are rejected. All required sources must exist before staging begins. Existing staged files of the same size are skipped; different sizes are replaced. On a mounted drive, files are copied with `shutil.copyfile` because Python's read/write copy lost data on the PC's drive over CIFS. A file whose data the PC temporarily refuses (errno EAGAIN or EBUSY) is copied again, up to 20 times, 15 seconds apart. The repository is public: ROMs and artwork never go in it, only their paths.

Manifest directives can appear alongside entries:

- `@target install` stages paths relative to the install folder instead of `fixtures/<name>`; the default is fixtures. No Manage From list is printed for an install target.
- `@root appdata/retrofe` sets the RetroFE root relative to the install folder. The build is deployed under that root, and `retrofe-root.txt` records it for later deployments. Without this directive the install folder is the root. Install targets cannot overlap the root's `retrofe/` build folder.
- `@set <target-file> <key> = <value>` updates a staged UTF-8 text file after copying. It replaces the first uncommented setting, comments out later duplicates, or appends the setting if absent. The file must be staged by the manifest; its BOM and line endings are preserved. Repeat the directive for multiple settings.

## OneSauce install

`RetroFE-OnesaUCE` runs OneSauce's own data: its `settings.conf`, `controls.conf`, menus, collections and the Aeon Nox theme, in OneSauce's folder layout, so its `%RETROFE_PATH%/../..` paths work unchanged. The RetroFE root is `appdata\retrofe` and the program is `appdata\retrofe\retrofe\retrofe.exe` (`retrofe-root.txt` tells `deploy_test_build.py`). Only two settings differ from OneSauce: `layout = Aeon Nox` and `homeMenu = yes` (so Manage can be reached; Browse opens OneSauce's Main menu). Only `menu/<entry>.txt` files are staged, never `menu.txt` (which wins over `menu/` and lists the owner's test entries), so each menu shows just what was staged.

Round 47 stages the whole menu tree with one entry in each submenu: Nintendo Entertainment System (1 CONSOLES), Sinclair ZX Spectrum (1 COMPUTERS), Nintendo Game Boy (1 HANDHELDS), and under 1 ARCADES the MAME games of 1 Fighting, Nichibutsu, Williams Classics and Trackball (1 COLLECTIONS), which 02 ARCADE ALL lists together; THEMES lists Aeon Nox. About 9.7 GB.

```sh
python3 Scripts/test-build/make_test_install.py --fixtures onesauce --dry-run
python3 Scripts/test-build/make_test_install.py --fixtures onesauce --install RetroFE-OnesaUCE --path /mnt/remotes/JOHN-DESKTOP_retrofe
python3 Scripts/test-build/deploy_test_build.py --install RetroFE-OnesaUCE --path /mnt/remotes/JOHN-DESKTOP_retrofe
```

The manifest was generated from the share's `.sub` lists (the games present and not in MAME's exclude list, without the 7 whose OneSauce launcher isn't lr-mame2003_plus or lr-fbneo). On the PC, start `RetroFE-OnesaUCE\appdata\retrofe\retrofe\retrofe.exe`:

1. Browse: Aeon Nox draws OneSauce's Main menu; go through every submenu down to each list and back (Escape or F11 is Back).
2. Manage > Launchers > **Used but not defined** lists the launchers the collections name. Create each with that exact name, through **Add a launcher**: Emulator > RetroArch (install it the first time, then Apply), Core > the core below (install, Apply), Create.

   | Launcher | Core | Used by |
   |---|---|---|
   | lr-fceumm | fceumm | NES |
   | lr-nestopia | nestopia | 19 NES games OneSauce starts with it |
   | lr-fuse | fuse | ZX Spectrum |
   | lr-gambatte | gambatte | Game Boy |
   | lr-mame2003_plus | mame2003_plus | the arcade lists |
   | lr-fbneo | fbneo | 84 arcade games OneSauce starts with it (Neo Geo and others) |

3. Copy `RetroFE-OnesaUCE\base_assets\bios\neogeo.zip` into `RetroFE-OnesaUCE\appdata\retrofe\emulators\RetroArch\system\` (the Neo Geo games need it).
4. Start a game from each list, including a Neo Geo one (e.g. King of Fighters 98 under 1 Fighting), and check artwork, videos and titles in the lists.

## Large install

When the OneSauce share is back, check the folder names and size first, then stage and create the install:

```sh
python3 Scripts/test-build/make_test_install.py --fixtures large --dry-run
python3 Scripts/test-build/make_test_install.py --fixtures large --path /mnt/remotes/JOHN-DESKTOP_retrofe
```

On the PC, start `RetroFE-Large\retrofe\retrofe.exe`:

1. In Manage, choose **Add a launcher > Download an emulator > RetroArch**, then download these RetroArch cores: `fceumm` (NES), `snes9x` (SNES), `genesis_plus_gx` (Genesis and Master System), `stella` (Atari 2600), `gambatte` (Game Boy and Game Boy Color), `mgba` (Game Boy Advance), `mednafen_pce_fast` (NEC TurboGrafx-16), and `mame2003_plus` (MAME; OneSauce's MAME sets are for it). Each core install creates a `RetroArch <core>` launcher.
2. Add a system for each staged system, choosing its launcher above and naming it to match the staged folder.
3. Add games from each staged `collections\<System>\roms` folder with **Copy artwork too** and **Copy titles and years too** on.
4. In Browse, check for real titles and years where the hyperlist has them, check artwork, and start a game from each system. Record how long the first start and Add games take, and anything slow or wrong in lists of about 1,000 games.

## Starter checklist

Run `make_test_install.py --fixtures starter` first. On the PC, start `RetroFE-Starter\retrofe\retrofe.exe`.

1. Install RetroArch for Windows x64 under `RetroFE-Starter\emulators\RetroArch`, with the `fceumm`, `genesis_plus_gx` and `mame2003_plus` cores (OneSauce's MAME files are sets for `mame2003_plus`, not current MAME). In RetroArch, run **Online Updater > Update Core Info Files**.
2. Manage > Launchers: add a launcher for each core (Program `retroarch.exe`, then its Core file).
3. Manage > Systems > **Add a system**, three times, choosing each launcher. The name and extensions come from the core's `.info` file. Type the names `Nintendo Entertainment System`, `Sega Genesis` and `MAME`, so they match the staged folders. For NES, add `dat` to the extensions: `fceumm` doesn't list it, and Little Lancelot is a `.dat`.
4. For each system choose **Add games**. In **From**, pick its staged `roms` folder, leave **Copy artwork too** on, and copy. NES with **Include subfolders** on finds 12 games (Contra is in `More games`), Genesis 10 and MAME 10. A second Copy counts them all as already there.
5. Close Manage. Browse lists every game with its exact name (`Addams Family, The (USA)`, `Bill & Ted's...`, `Awesome Possum... ...`). Start one game from each system.
6. Check Browse and a game's Media screen in Manage. Excitebike has no art, and Metroid's art has no game and is not copied.
7. Expected, not a bug, until there is a game database:
   - MAME shows file names (`1942`, `dkong`), because a release ships no `meta\` database.
   - Genesis front art and logos are named after titles (`Sonic The Hedgehog.png`), so they don't match the files. Only the stories show.
   - pacman's front art is under its parent `puckman`, which RetroFE can't know without metadata.

`RetroFE/Tests/FirstSetupTests.cpp` (suite "first setup", run by ctest) replays steps 2-6 through Manage's model on an empty root, with stand-ins for the Starter files and `retrofe_fake_emulator` as RetroArch: the three launchers, the names and extensions suggested from the cores' `.info` files, the systems in `settings.conf` and the top menu, Add games' counts and a second Copy, every game listed as Browse builds it and found in Games, a game per system (and Contra, and Little Lancelot's `.dat`) started with the command RetroFE builds (`-L`, the core and the game each one argument, in RetroArch's folder), and the Media screens after Add games copies the matching artwork. The PC is still needed for step 1 and real RetroArch with its cores (that the games actually play), how the screens look, controllers, and fullscreen.

Windows CI also runs the real program in both kinds of install and publishes screenshots of each step: [screens/README.md](screens/README.md) and [docs/CI.md](../../docs/CI.md).

With `RETROFE_KEEP_FIRST_SETUP` set, the test keeps the finished install in `root/` and the staged files in sibling `downloads/` for the screens installs.

The SMB path is covered by tests using a stand-in for smbclient; it still needs a real run against the PC.
