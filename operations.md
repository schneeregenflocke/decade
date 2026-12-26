# decade — build and operations

Build, tests, headless runs and the lint gates. Principles, architecture and conventions stand in [AGENTS.md](AGENTS.md).

## Operations

### Build

#### Building

The build runs on [CMake](https://cmake.org/cmake/help/latest/) with the [Ninja](https://ninja-build.org/manual.html) generator. One build directory, `build/`, holds one compiler — GCC or clang, chosen when you configure. `compile_commands.json` gets exported for clangd.

The choice decides which targets exist (why: [AGENTS.md](AGENTS.md), *Warnings, the clang-tidy and the sanitizer gate*). Under GCC the `clang-tidy` target is absent, and `ninja` answers `unknown target`.

Initialise the submodules once after cloning (their state at any time through `git submodule status`):

```bash
git submodule update --init --recursive
```

Reconfigure (only when `CMakeLists.txt` or a dependency changes) — the first line for GCC, the second for clang; the second overwrites the first in the same directory:

```bash
cmake -S . -B build -G Ninja
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
```

[ccache](https://ccache.dev/) is optional and shortens a rebuild after a wiped `build/` or a branch switch: 220 s against 6 s, measured on 2026-12-23. Append this to the configure line:

```bash
-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
```

`ccache -s` shows the hit rate. The cache keeps itself below 5 GB, and a compiler upgrade, a changed flag, header or `#embed` file misses on its own, so nobody has to clear it. If you suspect a broken object file, delete that file and rebuild with `CCACHE_RECACHE=1`; `ccache -C` empties the whole cache.

Build (from the repository root; the Ninja file sits in `build/`):

```bash
ninja -C build
```

Start the GUI:

```bash
./build/decade
```

#### Tests

`tests/` mirrors the `src/` structure; the toolkit-free headers are unit-tested directly. After building:

```bash
ctest --test-dir build -j
```

A panel gets tested through simulated input rather than through its handlers: `Qt6::Test` sends a click over `QWindowSystemInterface`, so it walks the route a real one walks — hit test, grab, focus — and the assertion stands at the far end of the wiring instead of beside the widget. Two consequences carry the setup. The binary brings its own `main` (`tests/main.cpp`) instead of linking `gtest_main`, because a widget needs a `QApplication` before it exists. And that `main` defaults to the `offscreen` platform, so CI needs no display; `QT_QPA_PLATFORM` overrides it when you want to watch a run on a real one. The plugin carries no `QOpenGLWidget`, so anything reaching the canvas needs a real display either way.

`tests/application/test_program.cpp` brings that display along: it starts the finished program, command line to exit code, under an [Xvfb](https://www.x.org/releases/current/doc/man/man1/Xvfb.1.xhtml) of its own with Mesa's software renderer, so neither a session nor a graphics card decides about the outcome. Without `Xvfb` on the path these tests get skipped; CI installs `xvfb` and `libgl1-mesa-dri` for them.

#### Installing

`cmake --install` places the binary and the licence texts the dialogue also carries:

```bash
cmake -S . -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/some/where
cmake --build build
cmake --install build            # bin/decade, share/decade/licenses/
```

### Startup file

A startup file (a project as `.json`, in either case, or CSV) gets passed as a positional argument alone; without one, an empty project starts.

```bash
# CSV import
./build/decade examples/sample_dates.csv
```

### Headless runs

The binary honours several command line options in GNU syntax (`--name=value` or `--name value`; `--help` shows them all) for non-interactive use — CI, screenshots, smoke tests. The option vocabulary stands in `AddRuntimeOptions` (`src/application/runtime_options.cpp`).

**Image capture** — two options capture two different things; they are not redundant:

- `--dump-png=<path>` — the **page** alone, through an off-screen FBO: whatever of a calendar sized in millimetres runs past it gets clipped. Resolution and multisampling: the project's PNG export settings, a white background, no app chrome. Needs: OpenGL alone. The multisamples it asks for (16 by default) get capped at what the driver offers — 16 on the NVIDIA GPU, 8 under llvmpipe — so a headless export is a little coarser than one off the graphics card, but never black ([#49](https://github.com/schneeregenflocke/decade/issues/49)). `--debug-log` names the count actually used.
- `--dump-window-png=<path>` — the **whole window**: tabs plus panels (`QWidget::grab`) with the canvas content composed on top. Resolution: screen resolution. `grab()` renders the widgets rather than reading the screen, and `QOpenGLWidget` draws into a framebuffer object that can be read back — so this needs no X11 any more and works under Wayland too.

Take `--dump-png` for a clean high-DPI export of the drawing itself, `--dump-window-png` for the real GUI including chrome. `--dump-window-png` gets queued on the event loop, so the first paint has already happened.

**The two channels.** A run without `--debug-log` writes **nothing** on stdout, and on stderr only what the user has to act on: a startup file that would not load, an option value that got ignored, a shader that would not compile, a device that failed. Everything else — progress, versions, sizes, frame rates, the shader inventory — is diagnosis and hangs on `--debug-log`. A silent run therefore means "nothing to report", and any line at all is worth reading. The switch itself lives in `decade_debug::LogEnabled()` (`src/common/debug_log.hpp`), which `RunDecadeApp` sets from the option.

**The exit code** is 0 when the run did everything the command line asked for, and 1 otherwise: a startup file that did not load, an image that was not written, a tab, node or entry that does not exist, an option value that got ignored, a script that could not be read or whose step failed. The window opens and stays all the same, so an interactive run goes on after a failed startup file and returns the code once it closes. CSV rows without a period are a notice alone, because a header row is one too.

**Steering:**

- `--dump-png-dpi=<dpi>` — the export DPI for `--dump-png`; the project's PNG export resolution when unset. Used for high-resolution README renderings, for instance.
- `--exit-after-ms=<ms>` — closes the main window after N ms by itself, without a question about unsaved changes. A dialogue still open gets cancelled.
- `--select-tab=<label>` — preselects a notebook tab by label at start (case-insensitive), for screenshotting a particular tab.
- `--debug-log` — switches on OpenGL and runtime debug logging. It also lets Qt's own `qDebug`/`qInfo` messages through; without it they stay silent, while a `qWarning` and anything above always reaches stderr, with its logging category in front. The message handler sits in `src/application/decade_app.cpp`.
- `--debug-hover-bar=<index>` — highlights the bar of the date entry with the given index (from 0, one below the table's Number) at start as though it were hovered, every piece of it, to screenshot or debug the hover path without a live cursor.
- `--debug-hover-title` — the same for the title frame; it beats `--debug-hover-bar`, because at most one element is ever hovered.
- `--debug-edit-title=<text>` — opens the title edit after loading, like a double click, and types `<text>` into it; empty means open alone, with everything selected. The edit stays open, so cursor and selection stand in the image.
- `--debug-select-node=<path>` — selects the scene tree node at `path` (`root/.../name`) at start and thereby walks the real selection path (the scene tab detail grid plus the calendar selection highlight of the node and its subtree) without a pointing device.

A typical smoke test (passing the sample data explicitly):

```bash
stdbuf -oL -eL timeout 12 ./build/decade \
  --dump-png=/tmp/decade_render.png --exit-after-ms=2000 examples/sample_dates.csv
```

A full UI screenshot (tabs plus panels plus canvas) of a particular tab. It runs on a normal session, X11 and Wayland alike, because nothing is read off the screen:

```bash
timeout 30 ./build/decade --select-tab=Timeframe \
  --dump-window-png=/tmp/decade_ui.png --exit-after-ms=3000 examples/sample_dates.csv
```

Without a display, use **Xvfb** — and *not* `QT_QPA_PLATFORM=offscreen`. That plugin carries no `QOpenGLWidget` as a child widget ("QOpenGLWidget is not supported on this platform"), so the run reports a missing OpenGL widget and ends with exit code 1. The platform stands there explicitly, because under a Wayland session Qt would otherwise open the window on the desktop.

```bash
xvfb-run -a -s "-screen 0 1600x1000x24" \
  env LIBGL_ALWAYS_SOFTWARE=1 QT_QPA_PLATFORM=xcb \
  timeout 30 ./build/decade --select-tab=Timeframe \
  --dump-window-png=/tmp/decade_ui.png --exit-after-ms=3000 examples/sample_dates.csv
```

**Comparing two renders**, when a change should leave the page untouched: a `--dump-png` before and after. No gate runs it. The two files never match byte for byte: from run to run the multisampling moves a few pixels by one step in one channel — 24 of 3.9 million with `examples/sample_dates.csv` on the laptop's GPU. One step is 0.4 %, so a fuzz of 0.5 % absorbs it:

```bash
magick compare -metric AE -fuzz 0.5% before.png after.png diff.png   # 0: the same page
```

### GUI scripts

`--script=<path>` plays a list of steps against the running window through `QTest`, so each step takes the route a person's input takes. A step finds a widget by what a person reads: a tab label, a button text, a column header, the label beside a combo box. Every step checks its own effect, so a step that did not land fails instead of passing silently. A failing step prints `script: line N: …` on stderr and ends the run with exit code 1; `--debug-log` echoes every step before it runs.

One step per line, words split at blanks, a double-quoted word may hold blanks, `#` starts a comment. Rows count from 1, top to bottom.

- `tab <label>` — clicks the tab.
- `click <text>` — clicks the one visible, enabled button reading `<text>`.
- `edit-cell <row> <column> <text>` — clicks the cell, presses F2, types, presses Return.
- `select-rows <rows…>` — clicks the first row, Ctrl-clicks the rest; ranges as `11-23`.
- `choose <label> <entry>` — opens the combo box beside the label and picks the entry by keyboard.
- `pick-color <row> <#rrggbb>` — clicks the row's Color button, types the value into the dialogue's HTML field, clicks OK.
- `menu <menu> <entry>` — opens a menu of the menu bar and clicks the entry; an ellipsis and the mnemonic `&` do not count.
- `file-dialog <path>` — types the path into the open file dialogue and confirms. For a file that exists, `click Yes` has to follow and answer whether to replace it. After `menu File "Import csv"` the entries wait in the CSV tab for `click "Transfer to Entries…"` and `click Yes`.
- `wait <ms>` — holds the next step back.
- `quit` — closes the window without a question about unsaved changes. A dialogue still open gets cancelled. `menu File Exit` asks as it asks a person; `click Save`, `click Discard` or `click Cancel` answers.

A step that opens a modal dialogue (File → Save As) returns only once the dialogue closes, which is why the runner arms the next step before it runs the current one; that step fills the dialogue in from inside its event loop — `file-dialog <path>` follows `menu File "Save As"`. A script run switches native dialogues off (`Qt::AA_DontUseNativeDialogs`): a native one lives outside the application, a portal under Wayland, where no step reaches its fields.

`click Export` in the PNG Export tab returns once the page is rendered, while the compression runs on in the background. Hold `quit` back with a `wait` until the file is there: closing stops the writer and removes the unfinished file.

The run needs a display, like every run that reaches the canvas. Watch it on the session, and keep stderr in a file so a Qt warning stays readable next to the step that caused it; `QT_FATAL_WARNINGS=1` turns the first warning into an abort:

```bash
./build/decade --debug-log --script=steps.txt 2> run.log
```

### Build checks

The rule behind them — **warnings break the build, never suppress them** — stands in [AGENTS.md](AGENTS.md), section "Warnings, the clang-tidy and the sanitizer gate". Here are the commands.

**The enforcement gate (a build breaker).** It runs clang-tidy over every translation unit under `src/` — each one carrying its own headers in through `HeaderFilterRegex` — and grades every finding as an error:

```bash
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build build --target clang-tidy   # fails on EVERY finding
```

The first line is the whole prerequisite: the target exists under clang alone. The gate sits *outside* the standard build, so normal compiles stay fast — run it explicitly or in CI. `run-clang-tidy` spreads the units over the cores, and the path prefix it takes as a regex keeps the `external/` submodules and the generated moc unit out.

It needs no extra arguments: everything in the database is spelled for the compiler that reads it.

The full run (a report in `build/clang-tidy.log`):

```bash
clang-tidy -p build src/**/*.cpp src/**/*.hpp 2>&1 | tee build/clang-tidy.log
```

Auto-fix for a single check group (`modernize-*` for instance, without `--fix-errors`):

```bash
clang-tidy -p build --fix --fix-notes \
  --checks='-*,modernize-*,-modernize-use-trailing-return-type' \
  src/**/*.cpp src/**/*.hpp
```

`src/**/*.cpp src/**/*.hpp` presumes the shell supports recursive globs (zsh by default; bash only after `shopt -s globstar`).

#### Hooks

`pre-commit install` once per clone sets up both stages ([pre-commit](https://pre-commit.com/), configuration in `.pre-commit-config.yaml`):

- **Commit:** file hygiene, clang-format, then `scripts/check-touched-files.sh` twice — clang-tidy over the touched units under `src/`, `clangd --check` over the touched files under `src/` and `tests/`.
- **Push:** build and ctest.

clang-tidy reads a touched header through the unit of the same name; a header without one waits for the gate in CI. The hook reads whichever `build/` stands there and takes GCC's own options out on the command line; the gate stays on a clang database.

#### What the editor sees

clangd is the third reader of the sources, and unlike the two gates it reports into an editor nobody else is sitting in front of. `--check` parses one file the way the language server would and prints to the terminal:

```bash
clangd --check=src/domain/date.cpp 2>&1 | grep -E "Line [0-9]+:|All checks"
```

The filter matters: the output is a whole session log, the diagnostics are the lines carrying a source position, and the `tweak: … ==> FAIL` lines are `--check` probing code actions, not findings. Over a set of files, one at a time — there is no project-wide mode:

```bash
for f in src/domain/*.cpp; do clangd --check="$f" 2>&1 | grep -E "Line [0-9]+:" | sed "s|^|$f |"; done
```

`--check` prints **errors** alone (measured against clangd 23.1.7). A compiler warning shows up where the file builds with `-Werror`, so under `src/` but not under `tests/`. A clang-tidy finding shows up only when `.clang-tidy` grades it through `WarningsAsErrors`; here the gate does that on its command line, so clang-tidy findings reach the editor but not `--check`. What clangd adds over the gate: it parses a header on its own and so finds one that does not include what it uses.

Whichever compiler `build/` holds is the one clangd sees. Under GCC it meets `-mno-direct-extern-access`, and `.clangd` cuts that with `CompileFlags.Remove` and adds `-Wno-c23-extensions` for `#embed`; the file reaches clangd alone, and under clang it changes nothing. Unknown GCC *warning* options need no counterpart, because clangd drops those diagnostics silently.

#### Sanitizers and Valgrind

The second gate beside clang-tidy: the code runs instrumented, or under Valgrind, instead of merely being read. Each target configures a build folder of its own under `build/`, rebuilds everything in it and runs `ctest` there — a run finds errors, a build alone does not. Flags: [GCC, instrumentation options](https://gcc.gnu.org/onlinedocs/gcc-9.2.0/gcc/Instrumentation-Options.html).

```bash
cmake --build build --target sanitize-address   # the gate run, see below
cmake --build build --target sanitize-memory    # diagnosis, needs a clang build/
cmake --build build --target valgrind           # diagnosis, needs valgrind installed
```

`sanitize-address` exists under both compilers and instruments with whichever one configured `build/`; CI runs GCC's. `sanitize-memory` exists under clang alone — no other compiler knows MemorySanitizer. `valgrind` exists under both, once CMake finds the program.

- **`sanitize-address`** is the gate. It combines AddressSanitizer (buffer overruns, use-after-free), LeakSanitizer and UndefinedBehaviorSanitizer. `-fno-sanitize-recover=all` is needed, because UBSan would otherwise merely report and carry on — the gate would stay green. `=undefined` is not enough: it leaves out the two float checks below. LeakSanitizer already sits inside AddressSanitizer on Linux; it is named anyway, so the intent stands in the target.
- `ASAN_OPTIONS` carries the runtime checks the [OpenSSF hardening guide](https://best.openssf.org/Compiler-Hardening-Guides/Compiler-Options-Hardening-Guide-for-C-and-C++) names: strict string arguments, use after return, and the initialisation order of globals across units.
- `_GLIBCXX_ASSERTIONS` rides along. It is no sanitizer, but it closes a hole they leave: reading past a container's size while it still has capacity stays inside the allocation, so AddressSanitizer sees nothing — `v.front()` on an empty vector after `reserve()` hands back garbage and runs on.
- `float-cast-overflow` and `float-divide-by-zero` stand **beside** `undefined`, because GCC folds neither into it (checked against GCC 16 on 2026-08-06 — a cast of 7.87e30 to `size_t` passes unremarked under plain `-fsanitize=undefined`). Whoever extends the flag list checks the same way: write the smallest program that triggers the class, compile it with the gate's flags and see whether it fires. A flag nobody has seen fire buys nothing.
- **`sanitize-memory`** is a diagnostic tool, not a gate. MemorySanitizer (uninitialised reads) excludes AddressSanitizer — the compiler rejects the combination — and clang alone knows it, hence a second target. It demands that **every** dependency be instrumented; with the system libstdc++ and gtest it reports false alarms out of foreign code and breaks off during test discovery already. Building the whole project under clang changes nothing about that: the blocker is the dependencies, not the compiler of our own units. It would become usable only with a self-built, instrumented libc++ plus a rebuilt gtest, ICU and Qt.
- **`valgrind`** is a diagnostic tool too, and the one that answers for uninitialised reads today: [Memcheck](https://valgrind.org/docs/manual/mc-manual.html) runs the finished program on a simulated processor and follows every access, foreign libraries included, so nothing needs instrumenting. It and AddressSanitizer exclude each other. It sees what the tests run and nothing else: GoogleTest prints a value only when a comparison fails, so a green run never reaches that code.
  - A start under Valgrind costs seconds, so the tests share one process per core (`DECADE_TEST_SHARDS`) instead of getting one each.
  - Two shortcuts in Qt read past their data on purpose and would drown a finding. `QT_ENABLE_REGEXP_JIT=0` switches off the JIT of the regular expressions, `QT_NO_CPU_FEATURE=aes` the AES hash.
  - The program tests stay out: they start `decade` as a process of its own, which Valgrind does not follow, and Qt's process start reports a `waitid` of its own.
- `embed-resource` runs during the build and is exempt through `-fno-sanitize=all`: a finding in the tool would break the build instead of checking the program.
- The GUI binary in the sanitizer folder (`build/san-address/decade`) starts under Xvfb as usual; the GL drivers hold memory on exit, so a leak report out of that says little.

#### clang-format

`.clang-format` is the binding source for the formatting ([ClangFormat documentation](https://clang.llvm.org/docs/ClangFormat.html)) and says one thing: `BasedOnStyle: Google`, without a single deviation. Keep it that way — a `--dump-config` in that file names every option of the version that wrote it, and an older clang-format then aborts on the first unknown key and silently formats by the LLVM default instead.

Format the tree:

```bash
find . -regex '.*\.\(cpp\|cxx\|hpp\|cc\|h\)' -not -path './build/*' -not -path './external/*' -exec clang-format -style=file -i {} +
```

Ask instead of change — the same command CI runs:

```bash
git ls-files '*.hpp' '*.cpp' | grep -v '^external/' | xargs clang-format --dry-run -Werror
```

Formatting commits stand in `.git-blame-ignore-revs`, so `git blame` walks past them to the change that gave a line its meaning. Every clone activates that once:

```bash
git config blame.ignoreRevsFile .git-blame-ignore-revs
```

#### CI

CI runs on our own [Forgejo instance](https://forgejo.blem.ch/), not on GitHub Actions. `.github/workflows/cmake.yml` runs on demand alone (`gh workflow run cmake.yml`) and takes part in no push; it builds what Forgejo leaves out, a Release with the GCC Ubuntu ships. The chain, analogous to `blem-website`:

- `git push origin main` (GitHub) → the GitHub webhook calls the `mirror-sync` API → the pull mirror `github-mirror/decade` syncs at once → the sync fires the push event for `.forgejo/workflows/build.yml`.
- The workflow (`runs-on: runner-laptop-omen`) runs in an `ubuntu:26.04` container **exclusively** on the CI runner on the laptop `omen` — `runner-<host>` is the exclusive runner label (against the shared `ubuntu-ci`). The heavy C++ build (Qt, submodules) must not land on `rpi4`, an RPi 4 with 4 GB of RAM: there it fails on the 1200 MB limit the runner caps job containers at. Is the laptop off, the job waits in the queue instead of falling back to another host. The runner stack is [`forgejo-runner-shared`](https://github.com/schneeregenflocke/stacks/tree/main/forgejo-runner-shared), deployed by Ansible as `forgejo-runner-shared-laptop-omen`; the label scheme stands in the [runner README](https://github.com/schneeregenflocke/stacks/blob/main/forgejo-runner-homelab/README.md).
- Steps: apt dependencies → checkout with submodules → the clang-format gate → `cmake` and `ninja` (with `-Werror`) → `ctest` → the clang-tidy gate → `sanitize-address`.
- The clang-format gate runs first, because it needs no build. It exists because the pre-commit hook does not gate anything: it lives in the clone and only after `pre-commit install` (one call installs the commit and the push hooks), and the drift of [#63](https://github.com/schneeregenflocke/decade/issues/63) grew in a clone that had never run it.
- `sanitize-address` builds the tree a second time, instrumented; with the clang job, one CI run compiles the project three times. All three take unchanged objects from ccache, whose cache outlives the job in the Docker volume `decade-ccache` on omen. `sanitize-memory` deliberately does not run in CI: it breaks off on the uninstrumented libstdc++ and gtest and stays a local diagnostic tool.

#### Reading the CI status

[The run list in the browser](https://forgejo.blem.ch/github-mirror/decade/actions) needs an Authelia session. The API needs a token and the tunnel address: under `forgejo.blem.ch` Authelia answers with a 302 to its login page, token or not. The token sits in OpenBao under `secret/api/forgejo`, field `token`; where it comes from and which scopes it carries stands in the [forgejo README](https://github.com/schneeregenflocke/stacks/blob/main/forgejo/README.md), the login in the [openbao role README](https://github.com/schneeregenflocke/ansible-project/blob/main/collections/ansible_collections/schneeregenflocke/homelab/roles/openbao/README.md). Both need the WireGuard link.

```bash
export BAO_ADDR=http://10.0.0.6:8200
FJ=$(bao kv get -mount=secret -field=token api/forgejo)

# the last ten runs, one line each
curl -s -H "Authorization: token $FJ" \
  "http://10.0.0.1:3000/api/v1/repos/github-mirror/decade/actions/tasks?page=1&limit=10" \
  | jq -r '.workflow_runs[] | "\(.run_started_at)  \(.name)  \(.status)"'
```

`name` is the **job** name, so one push yields two runs, `gcc` and `clang` — a green `gcc` beside a red `clang` is the normal shape of a clang-only finding, not a flake. `status` carries the outcome (`success`, `failure`, `cancelled`, `running`). `?status=failure` shortens the list to what is worth looking at.

The job log stays out of reach of the API — it sits zstd-compressed in the data volume, keyed by the task ID from the call above:

```bash
ssh rpi4 'docker exec forgejo sh -c "cat /data/gitea/actions_log/github-mirror/decade/<hash-prefix>/<task-id>.log.zst"' | zstd -d | less
```

The `<hash-prefix>` is no hash but the last byte of the task ID in hex (`printf '%02x' $((id % 256))`), so task 917 lies in `95/917.log.zst`. A finished job ends its log with `🏁 Job succeeded`, which is the outcome without any API at all.

**Without the token** two more sources answer, because the runner runs on this laptop. `docker logs forgejo-runner-shared-laptop-omen` writes one line per task it picks up, and `docker ps` names the job in the container it starts — `…TASK-87_…_JOB-clang` says which compiler is running right now. The outcome of every job stands in the Forgejo database:

```bash
ssh rpi4 'docker exec forgejo-postgres psql -U forgejo -d forgejo \
  -c "select id, name, status, started, stopped from action_run_job order by id desc limit 6"'
```

`status` is `1` for success, `2` for failure, `3` for cancelled. One trap: the task ID the runner logs is **not** the job ID in that table — the two counters drift apart. Match a run by `started`, a Unix timestamp, rather than by number.
