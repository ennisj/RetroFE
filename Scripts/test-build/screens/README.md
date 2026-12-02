# Screenshot test driver

This stdlib-only tool prepares small RetroFE installs and drives the real Windows executable with posted keyboard messages. For CI picture publication, see docs/CI.md.

```
python -I Scripts/test-build/screens/screens.py install --kind bare --exe path/retrofe.exe --dlls path/DLLs --common Package/Environment/Common out/bare
python -I Scripts/test-build/screens/screens.py install --kind starter --exe path/retrofe.exe --dlls path/DLLs --common Package/Environment/Common --setup path/kept-setup/root out/starter
python -I Scripts/test-build/screens/screens.py run --install out/bare --script Scripts/test-build/screens/scripts/bare-first-start.txt --out out/pictures --width 960 --height 540 --timeout 120
```

Run `RETROFE_KEEP_FIRST_SETUP=/path/to/empty-destination retrofe_tests` to retain the completed FirstSetupTests root and downloads; pass its `root` directory to the starter kind. The test uses stand-in ROMs and a fake emulator. An existing nonempty install destination is refused. Run writes numbered PNGs, results.json, and a copy of log.txt. A one-colour capture is marked `blank` in results.json.

Scripts use one command per line; blank lines and lines starting with `#` are ignored:

- `wait SECONDS`, `wait-drawn [TIMEOUT]` (until the window shows anything; default 60 seconds), `wait-log TEXT [TIMEOUT]` (default 30 seconds; a trailing number is interpreted as the timeout; RetroFE logs little at its default level)
- `prepare-remove PATTERN` (delete the install's files matching a glob) and `prepare-attrs PATH ELEMENT NAME=VALUE...` (set attributes on the first `<ELEMENT>` of an XML file, such as a test-only copy of a layout's menu settings) change the install before RetroFE starts; they must come before every other command
- `key NAME [xN] [hold SECONDS]` (default hold 0.1 seconds), `type TEXT`
- `shot NAME`, `expect-file PATH [TEXT]`, `expect-log TEXT`, `quit` (nothing may follow `quit`)
- `click X Y` posts a left click at client-area fractions from 0 to 1. Posted clicks reach layout-drawn forms; they do not reach ImGui.
- `expect-differs SHOTNAME LEFT TOP RIGHT BOTTOM` captures again and compares the specified region with an earlier named shot. Coordinates are fractions from 0 to 1. More than 0.1% of region pixels must change by over 8 in at least one RGB channel, allowing minor capture noise; choose a region that excludes unrelated animation such as the clock.
- `expect-same SHOTNAME LEFT TOP RIGHT BOTTOM` requires the region to match an earlier shot under the same pixel tolerance.

File paths are relative to the install; quote paths containing spaces. Key names include arrows, Return, Escape, Space, Tab, Backspace, Delete, Home, End, PageUp, PageDown, F1–F12, letters and digits. `type` posts character messages. The whole script is validated before launch. A failure exits 1 and is recorded in results.json. On CI a failing script fails the build, unless its first line starts with `# soft-fail` (ordinary step failures are warnings for a script still being tuned; crashes and install or startup failures still fail the build).

Pictures need human review for appearance. This cannot validate real GPUs, real emulators, or ImGui mouse input: posted mouse clicks do not reach ImGui. Windows capture and input need Windows CI; portable parsing, image encoding and install construction are tested on Linux.

`setup-*` starts from the bare install plus the fake RetroArch and `downloads/` from the first-setup hand-over. The folder is inside the install so the browser can reach it from RetroFE’s folder. The script exercises setup in the window; browser focus and press counts need tuning on Windows CI. `wait-file PATH [TIMEOUT [TEXT]]` waits for a file and, if supplied, the text within it; quote paths containing spaces for it and `expect-file`.
