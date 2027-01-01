# Automata Maker

A Qt app for drawing, running and converting automata. The algorithms come
from the [Automata Library](https://github.com/svpaulus1/Automata-Library), which
is included as a git submodule.

| Tab | What you can do |
|---|---|
| DFA, NFA | draw and run, an NFA also one move at a time; convert to each other and to a regex; minimize; complement |
| Regex | textbook notation or shorthand (`\d`, `[a-z]`, `{3}`); syntax tree; matching step by step with derivatives; convert to an NFA or minimal DFA |
| Grammar (CFG) | leftmost and rightmost derivations with a growing parse tree; CYK table; shift-reduce (SLR) parser; convert to a PDA |
| PDA | draw and run with an animated stack, or follow all guesses at once and click one to see its route; see whether it is deterministic; accept by final state or empty stack; convert to a grammar |
| Turing machine | draw and run; the tape slides under the head as cells are rewritten |

![A Turing machine in the middle of a run](docs/turing-machine.png)

![Following all guesses of a PDA for even-length palindromes](docs/pda-guesses.png)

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
| DFA, NFA | symbols | `a, b` (`~` in an NFA for ε) |
| PDA | `read, pop -> push` | `a, X -> YX` (Y, the symbol on the left, becomes the top; longer names need a space: `Y Z0`) |
| TM | `read -> write, L, R or N` | `0 -> X, R` (`N` keeps the head where it is) |

PDA and TM labels take one move per line (Shift+Enter) or separated by `;`.

Many similar moves can be typed as one, on the arrows of all machines:

| Type | for |
|---|---|
| `0..9`, `a..f` | all of these digits or letters: `a..z, _` in a DFA, `0..9, X -> YX` in a PDA, `0..9 -> R` in a TM |
| `0, 1 -> R` | several moves of a TM that write the same symbol or leave the cell as it is |
| `a..z, a..z -> ~` | the same letter in both places: read a and pop a, read b and pop b, ... |
| `a..z -> A..Z, R` | a becomes A, b becomes B, ... |

Type `~` for the empty string; the app shows it as ε. In a PDA it works for any
part of a move, and popping ε leaves the stack as it is. Regular expressions and
grammars use it too. On the arrows of an NFA or PDA, `eps` and `epsilon` work as
well. In a regular expression, `{}` is ∅, which matches nothing at all. F1 explains
these and all other symbols.

**Regular expressions**

The Regex tab reads the notation of the textbooks: `(a|b)*abb`, where every other
character is a symbol. Tick *Shorthand* for the notation of most programming
languages, as in `^\(?\d{3}\)?[-.\s]?\d{3}[-.\s]?\d{4}$`. The two are separate because
`.`, `[`, `{`, `^` and the space mean different things in them. With shorthand, every
character of the input is a symbol, also a space, which is shown as ␣. Backreferences
such as `\1` are not possible, because no finite automaton can do them.

**Running**

Type an input and press Enter. F10 and F9 step forward and back, F6 skips to
the result. Symbols with several characters are separated by spaces, as in
`id + id`. The box below the steps shows the current step in full; click a row to
go to that step. A long tape can be scrolled, and the wheel zooms the trees of the
Regex and Grammar tabs.

**Descriptions**

The *Description* page next to the steps has room to explain what a machine, regex
or grammar is meant to do. It is saved with the file. All examples have one.

**LaTeX**

*File > Export to LaTeX* turns the drawing into a document that compiles as it is.
*Edit > Copy the drawing as LaTeX* copies only the picture, for a document of your
own. The code uses TikZ and is meant to be read and changed:

```latex
\node[state,initial,accepting] (r_0) at (0,0)   {$r_0$};
\node[state]                   (r_1) at (2.9,0) {$r_1$};

\path[->] (r_0) edge [loop above] node {$0$} ()
          (r_0) edge [bend left] node {$1$} (r_1)
;
```

**Files**

Machines are saved in *AutomataMaker* in your documents folder. *File > Default
folder* changes that.

## Download

The [releases page](https://github.com/svpaulus1/Automata-Maker/releases) has the
app for 64-bit Windows and Linux. There is nothing to install.

**Windows 10 and 11:** extract all of the zip and start `AutomataMaker.exe`. The app
is not signed, so Windows may show "Windows protected your PC" the first time:
choose *More info > Run anyway*.

**Linux:** make the AppImage executable and start it. It needs a system from about
2022 or later, such as Ubuntu 22.04, Debian 12 or Fedora 36.

```
chmod +x AutomataMaker-*.AppImage
./AutomataMaker-*.AppImage
```

[CHANGELOG.md](CHANGELOG.md) lists what is new in each version.

## Building

You need CMake 3.21 or newer, a C++17 compiler and Qt 6.2 or newer (Widgets).

```
git clone --recurse-submodules https://github.com/svpaulus1/Automata-Maker.git
cd Automata-Maker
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

`test_core` covers the machines, runs, conversions and the LaTeX export. `test_gui` drives the
real window with mouse, keyboard and drop events.

## Layout

```
src/core    machines, runs, conversions, layout; uses the library, no Qt
src/gui     the Qt Widgets app
tests       GoogleTest tests for both
cmake       packaging for Windows
linux       packaging for Linux: icon, menu entry, AppImage script
windows     the icon for Windows
licenses    for the Qt libraries in the downloads
third_party the Automata Library (submodule)
```
