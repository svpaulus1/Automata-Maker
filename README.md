# Automata Maker

A Qt app for drawing, running and converting automata. The algorithms come
from [AT_project](https://github.com/svpaulus1/AT_project), which is included
as a git submodule.

| Tab | What you can do |
|---|---|
| DFA, NFA | draw and run; convert to each other and to a regex; minimize; complement |
| PDA | draw and run with an animated stack; accept by final state or empty stack |
| Turing machine | draw and run; the tape slides under the head as cells are rewritten |
| Regex | syntax tree; matching step by step with derivatives; convert to an NFA or minimal DFA |
| Grammar (CFG) | leftmost and rightmost derivations with a growing parse tree; CYK table; shift-reduce (SLR) parser; convert to a PDA |

![A Turing machine in the middle of a run](docs/turing-machine.png)

![Deriving an arithmetic expression from a grammar](docs/grammar.png)

## Using it

**Drawing**

- Drag a state from the toolbar onto the canvas, or double-click the canvas.
- Drag from the *edge* of a state to another state to connect them. Drag out
  and back in for a self-loop, or drop on empty canvas to create the next state.
- Drag the *middle* of a state to move it.
- Double-click a state or label to edit it. Right-click for everything else
  (start state, accepting, delete).

**Labels**

| Machine | Write | Example |
|---|---|---|
| DFA, NFA | symbols | `a, b` (`eps` for ε in an NFA) |
| PDA | `read, pop -> push` | `a, X -> Y X` (the first pushed symbol becomes the top) |
| TM | `read -> write, L or R` | `0 -> X, R` |

PDA and TM labels take one move per line (Shift+Enter) or separated by `;`.
In a PDA, `eps` works for any part; popping ε leaves the stack as it is.

**Running**

Type an input and press Enter. F10 and F9 step forward and back, F6 skips to
the result. Symbols with several characters are separated by spaces, as in
`id + id`.

## Download

The [releases page](https://github.com/svpaulus1/Automata-App/releases) has a zip
for 64-bit Windows 10 and 11. Extract all of it and start `AutomataMaker.exe`; there
is nothing to install. The app is not signed, so Windows may show "Windows
protected your PC" the first time: choose *More info > Run anyway*.

[CHANGELOG.md](CHANGELOG.md) lists what is new in each version.

## Building

You need CMake 3.21 or newer, a C++17 compiler and Qt 6.2 or newer (Widgets).

```
git clone --recurse-submodules https://github.com/svpaulus1/Automata-App.git
cd Automata-App
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x.x/<compiler>
cmake --build build --config Release
```

If you already cloned without the submodule, run `git submodule update --init`.

**Visual Studio:** install Qt for MSVC with the Qt online installer, use
*File > Open > CMake...* on `CMakeLists.txt`, and set `CMAKE_PREFIX_PATH`
(for example `C:/Qt/6.8.0/msvc2022_64`) under *Project > CMake Settings*. The Qt
DLLs are copied next to the executable after each build.

**Ubuntu:** `sudo apt install cmake g++ qt6-base-dev libgtest-dev`, and leave out
`CMAKE_PREFIX_PATH`.

## Tests

The tests use GoogleTest and run through CTest. An installed GoogleTest is used
if there is one; otherwise CMake downloads it.

```
ctest --test-dir build -C Release --output-on-failure -j4
```

`test_core` covers the machines, runs and conversions. `test_gui` drives the
real window with mouse, keyboard and drop events.

## Making a release

Versions are `MAJOR.MINOR.PATCH`:

- PATCH (0.1.0 to 0.1.1): only bug fixes.
- MINOR (0.1.1 to 0.2.0): new features; files saved by older versions still open.
- MAJOR (0.9.0 to 1.0.0): the first version you consider finished. After that,
  a change that breaks something for users, such as old files that no longer open.

1. Set the new version in the `project(...)` line of `CMakeLists.txt`.
2. In `CHANGELOG.md`, rename *Unreleased* to the version and date, for example
   `## [0.1.0] - 2026-12-31`, and start a new empty *Unreleased* above it.
3. Commit both as "Release 0.1.0" and push to `main`.
4. In *Developer PowerShell for VS*, build, test and package that commit:

   ```
   cmake -S . -B build
   cmake --build build --config Release
   ctest --test-dir build -C Release --output-on-failure
   cpack --config build/CPackConfig.cmake -C Release
   ```

   The result is `build/package/AutomataMaker-0.1.0-windows-x64.zip`. Try it on a PC
   without Qt and Visual Studio.
5. On GitHub, choose *Releases > Draft a new release*. Create the tag `v0.1.0` on
   `main`, paste the changelog entry, attach the zip and publish.

Never change a published version or move its tag; fix the problem in a new PATCH
version. On Linux, `cpack` makes a `.tar.gz` that needs Qt 6 on the other PC.

## Layout

```
src/core    machines, runs, conversions, layout; uses AT_project, no Qt
src/gui     the Qt Widgets app
tests       GoogleTest tests for both
cmake       packaging
licenses    for the Qt libraries in the Windows zip
third_party AT_project (submodule)
```
