# Changelog

## [Unreleased]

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
