# Changelog

## [Unreleased]

## [1.0.0] - 2026-12-31

### Added

- Regular expressions in shorthand: tick Shorthand in the Regex tab to use `\d`, `\w`, `\s`, `.`, `[a-z]`, `{3}`, `^`, `$` and more. The tab suggests it when an expression looks like shorthand. There are two new examples.
- PDA: To grammar makes a grammar that generates the words the PDA accepts, and explains what its variables stand for.
- PDA: with Show all guesses at once, click a branch or its row in the table to see only its route in the drawing. Stepping follows the branch.
- `0..9` or `a..z` on an arrow stands for all of these symbols, in all four machines and in the box for extra symbols. Five or more digits or letters in a row are shown as `0…9`, also in LaTeX.
- Several ranges in one move go through their symbols together: `a..z, a..z -> ~` in a PDA pops the letter that it reads, and `a..z -> A..Z, R` in a Turing machine writes the capital letter.
- Turing machine: `0, 1 -> R` is short for one move for each symbol.
- An example with ranges for DFAs, PDAs and Turing machines.
- A space can be a symbol. It is shown as `␣` and typed as `\s` on an arrow. In the same way, `\,` and `\~` are the symbols `,` and `~`.

### Changed

- Turing machine: the blank symbol of a new machine is `#` instead of `B`, because `B` is often needed as a letter. Saved machines keep the blank they have.
- Turing machine: moves on the same arrow that write the same symbol, or leave the cell as it is, share a line, such as `0, 1 → R`.
- Converted machines get more room between the states where the labels are long, and a loop moves to the other side if its label would cover a state.

### Fixed

- The buttons that scroll the tabs next to a drawing had no arrows.
- Variables with long names covered other nodes of the parse tree.
- `\` before a space in a regular expression could never match, because a space in the input only separated symbols.
- The symbol `,` could not be typed on the arrows of a PDA or Turing machine, and editing a label that had it did not work. It is typed as `\,`.

## [0.3.0] - 2026-12-26

### Added

- File > Export to LaTeX writes a drawing as a LaTeX document that uses TikZ. Edit > Copy the drawing as LaTeX copies only the picture, to paste into a document.
- A Description page next to the steps, to explain what a machine, regex or grammar is for. It is saved with the file, and all examples have one.
- Turing machine: `N` (or `S`) as the direction of a move keeps the head where it is.
- The parse tree and the syntax tree can be zoomed with the mouse wheel and moved by dragging.
- A tape that is too long for the window can be scrolled.
- An icon for the app on Windows, and for its windows on Linux.

### Changed

- CYK table: pointing at a cell says which part of the input it is about and which variables generate that part.
- Help > Symbols says where `eps` and `epsilon` can be typed instead of `~`.
- Regular expressions: ∅, which matches nothing at all, can be typed as `{}`. The two characters { and } next to each other are now `\{\}`.
- The folder in the documents where files are saved is called "AutomataMaker", without a space. An "Automata Maker" folder from version 0.2.0 stays in use until you rename it.

### Fixed

- The text that appears when pointing at the CYK table no longer flickers or stays away.
- Saving under a name that was typed without `.automaton` asks before it replaces a file.

## [0.2.0] - 2026-12-23

### Added

- An AppImage for Linux, a single file that runs without installing anything.
- PDA: "Show all guesses at once" runs every branch side by side, each with its own stack.
- PDA: says whether the machine is deterministic, and which moves are in conflict if it is not.
- NFA: "One move at a time" splits every step into its moves.
- Steps: a box below the table shows the text of a step in full.
- Help > Symbols (F1) explains the symbols in labels, inputs, tables and definitions.
- File > Default folder chooses where the Save and Open dialogs start.

### Changed

- The empty string ε can be typed as `~` everywhere. ε, `eps` and `epsilon` still work as before, and old files still open. `~` can no longer be a symbol of its own, except in Turing machines and as `\~` in a regular expression.
- The tabs are ordered DFA, NFA, Regex, Grammar (CFG), PDA, Turing machine.
- The state for the empty set is called "Null" instead of ∅.
- Files are saved in "Automata Maker" in the documents folder, unless another default folder is chosen.

## [0.1.0] - 2026-12-23

Initial release.

### Added

- Tabs for DFAs, NFAs, PDAs, Turing machines, regular expressions and context-free grammars.
- Drawing: drag states onto the canvas, drag between them to connect, edit labels in place, undo and redo.
- Running an input step by step, with an animated tape and stack.
- Derivations, parse trees, the CYK table and SLR parsing for grammars.
- Conversions: DFA, NFA and regex into each other, grammar to PDA, minimize and complement.
- Saving and opening `.automaton` files, and built-in examples.
- A zip for Windows that runs without installing anything.
