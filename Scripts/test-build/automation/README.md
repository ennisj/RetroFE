# Setup recipes

Recipes are UTF-8, one step per line. Blank lines and lines beginning with `#` are ignored. Arguments are space separated; double quotes group spaces. `${ROOT}` is the absolute RetroFE root and `${RECIPE}` the recipe folder. Within `each`, `${row.id}` and `${row.label}` refer to the current row. `set`, `expect`, `expect-contains`, `wait-for`, `if` and `if-not` take their value from the rest of the line, without removing quotes.

| Step | Effect |
| --- | --- |
| `open FORM [NAME=VALUE ...]` | Open a screen with parameters. |
| `set KEY VALUE` | Set a binding. |
| `action NAME` | Run an action, failing if unavailable or unsuccessful. |
| `wait [SECONDS]` | Wait for background work (default 600 seconds). |
| `wait-for KEY VALUE` | Wait for a binding to equal the value. |
| `expect KEY VALUE` | Require equality. |
| `expect-contains KEY TEXT` | Require the text to appear. |
| `timeout SECONDS` | Set the timeout for later `wait-for` steps. |
| `pause SECONDS` | Pause to show the screen. |
| `log TEXT` | Write to the report. |
| `section NAME` | Start a named report section. |
| `on-error stop` / `on-error continue` | Stop on failure, or continue at the next section or loop row. |
| `each KEY [LIMIT]` ... `end` | Iterate a snapshot of rows (default limit 100000). |
| `if KEY VALUE` ... `end` | Run the body when equal. |
| `if-not KEY VALUE` ... `end` | Run the body when unequal. |

Blocks may nest. The report records the recipe, root, start time, build, each step and its result and duration, log messages, section summaries and final status. It is flushed after every step.

A future change (50b) will add `--automate` to run recipes in RetroFE's window.
