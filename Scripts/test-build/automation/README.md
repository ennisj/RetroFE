# Setup recipes

A recipe puts a test install into a known state through Manage's own steps (downloads, Add a system, Add games), so nobody has to follow a checklist by hand. `starter.txt` is the Starter checklist of [../README.md](../README.md), with RetroArch and its cores downloaded by Manage.

Running recipes inside RetroFE's window (`--automate`) is coming in round 50b. Until then they run headless in the tests: `RetroFE/Tests/AutomationTests.cpp` runs `starter.txt` on an empty root on every build, with a fake download server and stand-ins for the Starter files. The code is `RetroFE/Source/Automation` (`Recipe.h` parses, `Runner.h` runs).

## The language

UTF-8 text, one step per line. Blank lines and lines starting with `#` (after spaces) are ignored. Arguments are separated by spaces; a double-quoted argument may contain spaces (`"id=Sega Genesis"`), and its quotes are dropped. Where a step takes a VALUE or TEXT, that is the rest of the line, trimmed and used as written, quotes and spaces included.

Variables, everywhere: `${ROOT}` is the RetroFE root (absolute, native separators, no trailing separator) and `${RECIPE}` the recipe file's folder. Inside `each`, `${row.id}` and `${row.label}` are the current row's. `capture NAME KEY` reads a binding into `${NAME}` for later steps. Names contain letters, digits and underscores; `ROOT` and `RECIPE` are reserved. A captured name must appear after its capture in the file. Any other `${...}`, or a row variable outside `each`, is an error.

| Step | Meaning |
|---|---|
| `open FORM [NAME=VALUE ...]` | Show that screen with those parameters, as choosing it would (the screen shown before is left first, dropping unsaved changes it would warn about) |
| `set KEY VALUE` | Set a binding |
| `capture NAME KEY` | Read a binding into a variable for later steps |
| `action NAME` | Run an action. Fails with the reason if Manage says it can't run now, or with the result's message if it doesn't succeed |
| `wait [SECONDS]` | Until there's no background work (downloads, release checks, copies, the library being read again); fails after SECONDS, default 600 |
| `wait-for KEY VALUE` | Until the binding equals VALUE; fails after the current timeout |
| `expect KEY VALUE` | The binding must equal VALUE |
| `expect-contains KEY TEXT` | The binding must contain TEXT |
| `timeout SECONDS` | The limit for later `wait-for` steps (default 600) |
| `pause SECONDS` | Wait that long, so a person can look at the screen |
| `log TEXT` | Write TEXT to the report |
| `section NAME` | Start a named part of the recipe; the report sums each one up |
| `on-error stop` / `on-error continue` | After a failure: stop the recipe (the default), or count the failure and go on at the next `section` of the recipe's top level (inside `each`: with the next row) |
| `each KEY [LIMIT]` ... `end` | Run the steps up to `end` once for every row of the results list KEY, at most LIMIT (default 100000) rows, read once when the loop starts |
| `if KEY VALUE` ... `end` | Run the steps up to `end` only if the binding equals VALUE now |
| `if-not KEY VALUE` ... `end` | Only if it doesn't |

Blocks nest. Keys and actions are the forms' bindings (`download:isInstalled`, `system:importMessage`) and button actions (`download.install`, `system.copyGames`); the providers' headers in `RetroFE/Source/Manager` list them, and each built-in form's XML shows what its screen binds. The whole recipe is checked before anything runs: every unknown step, wrong number of arguments, bad number, unbalanced `end` and unknown variable is reported with its line number, and then nothing runs.

## The report

The runner writes a text report as it goes, flushed after every step, so it is still useful if RetroFE is closed or crashes:

- a header: the recipe's path, the root, the start time and the first line of the build's `BUILD.txt` (in `<root>\retrofe`), when there is one
- a line per step run: its line number, its text with the variables filled in, `OK` or `FAILED` with the reason, and how long it took; for `action`, the result's message; for `each`, how many rows; for `if`, whether it held
- after a failed step, the messages and statuses its screen shows (`download:message = ...`)
- `log` lines, and `Section: NAME` where each section starts
- a summary of each section: `Section NAME: N steps, M failed`
- a last line: `Finished: N steps, M failed`, `Stopped`, or `Failed at line L`

Section starts and the last line also go to RetroFE's log, at NOTICE. A run succeeds only if it finished with nothing failed.

## starter.txt

From an empty root, with the Starter fixtures in `fixtures\starter` beside the installs (`${ROOT}\..\fixtures\starter`, on the PC `\\JOHN-DESKTOP\retrofe\fixtures\starter`):

1. **RetroArch**: Download an emulator, then RetroArch's screen, Install, and wait for it.
2. **Cores**: `fceumm`, `genesis_plus_gx` and `mame2003_plus` from RetroArch's cores, each checked as installed with the launcher it makes: `RetroArch FCEUmm`, `RetroArch Genesis Plus GX` and `RetroArch MAME 2003-Plus` (`RetroArch` and the core's name from RetroArch's info file).
3. **Systems**: Add a system with each launcher, named `Nintendo Entertainment System`, `Sega Genesis` and `MAME` like the staged folders. The extensions are those the core's info file suggests, with `dat` added for NES (Little Lancelot is a `.dat`).
4. **Games**: Add games for each from its staged `roms` folder, with Include subfolders and Copy artwork too: 12, 10 and 10 games found, then copied.
5. **Done**: back on the Manage hub.

If RetroArch's download has no info files, the cores' launchers are named after their files instead (`RetroArch fceumm`) and the recipe stops at the first launcher check, saying so.
