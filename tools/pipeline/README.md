# Pipeline tools

Command-line tools for the development pipeline: the checks that pull
requests and AI agents have to pass. They need Python 3.11 or newer and git;
`index` also needs Doxygen, which the documentation build already requires. Their settings are in `.github/pipeline.toml`.

```bash
python3 tools/pipeline/pipeline.py pr-size                 # committed work against origin/main
python3 tools/pipeline/pipeline.py pr-size --head worktree # include uncommitted work and new files
python3 tools/pipeline/pipeline.py index --coverage out/build/coverage/coverage/raw
```

| Command | What it does |
| --- | --- |
| `index` | Writes the function index, `functions.json` and `functions.md`: every function in `include/` and `src/` (found with Doxygen) with its documentation, coverage from the raw reports of a coverage run, and status, plus the documentation of every class. |
| `gate` | Runs a workflow's gates on a change against an existing function index. CI uses it. It leaves out the workflow's `local_checks`. |
| `check` | Builds, tests, measures coverage, indexes and runs the gates on the working tree, the `local_checks` included: `changed_covered` lists every line and branch of the changed functions that a version of a template never reaches. |
| `task` | `start`, `show` or `clear` the task of the current worktree: its workflow and issue. |
| `hook-stop` | The Claude Code Stop hook: while the task's gates fail, sends the agent back to work. |
| `pr-size` | Counts the changed lines of library code and tests (without blank lines and comments) and the library files touched, and compares them with the budget. Exits 0 unless `--strict` is given. |

Run the tools' own tests from the repository root:

```bash
python3 -m unittest discover -s tools/pipeline/tests -t tools/pipeline
```
