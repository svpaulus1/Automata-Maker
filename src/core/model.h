//=============================================================================
// model.h
//
// The editable description of a state machine: what the canvas draws, what is
// saved to disk, and what bridge.h turns into the automata library's types.
// Unlike the library's classes a Machine may be incomplete or inconsistent
// (that is what it looks like while someone is drawing it); validate() lists
// what is still wrong.
//=============================================================================
#ifndef CORE_MODEL_H
#define CORE_MODEL_H

#include <functional>
#include <string>
#include <vector>

namespace core
{
    enum class Kind { DFA, NFA, PDA, TM };

    // The empty string.  ε is on no keyboard, so people type ~ and the app
    // shows ε; only text that is meant to be edited has the ~.
    const std::string EPSILON = "ε", TYPED_EPSILON = "~";
    // The same for the empty set, in regular expressions
    const std::string EMPTY_SET = "∅", TYPED_EMPTY_SET = "{}";
    // The space as a symbol.  An ordinary space only separates symbols.
    const std::string SPACE = "␣", TYPED_SPACE = "\\s";
    // True for both and for the other ways to type it: eps and epsilon.
    bool is_epsilon(const std::string & s);

    struct State
    {
        int id = -1;
        std::string name;
        bool accepting = false;
        double x = 0, y = 0;

        bool operator==(const State & s) const;
    };

    // One move.  Which fields matter depends on the kind of machine:
    //   DFA, NFA  read                         ("" is the empty string)
    //   PDA       read, pop -> push            (pop "" leaves the stack alone)
    //   TM        read -> write, move
    struct Rule
    {
        std::string read;
        std::string pop;
        std::vector< std::string > push;        // push[0] becomes the top
        std::string write;
        char move = 'R';                        // 'L', 'R' or 'N': stay

        bool operator==(const Rule & r) const;
    };

    // All moves between one ordered pair of states.
    struct Edge
    {
        int from = -1, to = -1;
        std::vector< Rule > rules;

        bool operator==(const Edge & e) const;
    };

    struct Machine
    {
        Kind kind = Kind::DFA;
        std::vector< State > states;
        std::vector< Edge > edges;
        int start = -1;

        // Symbols the user declared.  DFA, NFA, PDA: added to the symbols
        // found on the edges.  TM: the input alphabet; if empty, every tape
        // symbol except the blank is allowed as input.
        std::vector< std::string > alphabet;

        std::string bottom = "Z";               // PDA: initial stack symbol
        bool empty_stack = false;               // PDA: accept by empty stack
        std::string blank = "B";                // TM

        std::string description;                // what it is for, in the user's words

        bool operator==(const Machine & m) const;
        bool operator!=(const Machine & m) const { return !(*this == m); }

        const State * state(int id) const;
        State * state(int id);
        const State * state_named(const std::string & name) const;
        const Edge * edge(int from, int to) const;
        Edge * edge(int from, int to);

        int add_state(double x, double y, bool accepting = false,
                      const std::string & name = "");   // returns the id
        void remove_state(int id);                      // and its edges
        void remove_edge(int from, int to);
        std::string fresh_name() const;                 // q0, q1, ...
    };

    struct Problem
    {
        std::string text;
        bool fatal;             // the machine cannot run until this is fixed
    };
    std::vector< Problem > validate(const Machine & m);

    // The pairs of moves of a PDA that can both be possible at the same time,
    // as text.  The PDA is deterministic if there are none.
    std::vector< std::string > conflicts(const Machine & pda);

    // The input alphabet, sorted: declared symbols and symbols on the edges.
    std::vector< std::string > input_alphabet(const Machine & m);
    // Stack symbols (PDA) or tape symbols (TM), sorted.
    std::vector< std::string > work_alphabet(const Machine & m);

    //-------------------------------------------------------------------------
    // Text <-> rules
    //
    //   DFA, NFA   a, b            symbols separated by commas or spaces
    //   PDA        a, X -> Y X     one move per line (or separated by ;)
    //   TM         0 -> X, R       one move per line (or separated by ;);
    //                              L, R, or N (also S) to stay
    //              0, 1 -> R       several moves that write the same, or nothing new
    //
    // Everywhere, 0..9 stands for all of these digits or letters, as if there
    // were a move for each.  Several ranges in a move go through their symbols
    // together: a..z, a..z -> ~ pops the letter that it reads.
    //
    // For the empty string see is_epsilon(); "→" and "/" work like "->".
    // \, \~ \\ and \s are the symbols , ~ \ and ␣.
    // Throws std::invalid_argument with a message meant for the user.
    //-------------------------------------------------------------------------
    std::vector< Rule > parse_rules(const Machine & m, const std::string & text);
    // All rules as one would type them, to be edited.
    std::string rules_text(Kind kind, const std::vector< Rule > & rules);
    std::string rule_text(Kind kind, const Rule & r);

    // The same for the input alphabet.
    std::vector< std::string > parse_alphabet(Kind kind, const std::string & text);
    std::string alphabet_text(const std::vector< std::string > & symbols);

    // How the parts of a label are written.
    struct LabelStyle
    {
        std::function< std::string(const std::string &) > symbol;               // "" is the empty string
        // what a PDA pushes, from written symbols; spaced: they have to be kept apart
        std::function< std::string(const std::vector< std::string > &, bool spaced) > word;
        std::string list_dots, dots;            // in a range, in a list of symbols and elsewhere
        std::string arrow;
    };
    const LabelStyle & shown_style();           // 0…9, X → ε

    // The label of an arrow in parts: symbols (DFA, NFA) or lines (PDA, TM).
    // Moves next to each other share a part if they can be typed as one, except
    // for ranges with fewer than five symbols.
    struct LabelPart
    {
        int first, last;                        // the rules it stands for
        std::string text;
    };
    std::vector< LabelPart > label_parts(Kind kind, const std::vector< Rule > & rules,
                                         const LabelStyle & style = shown_style());

    // Split text into symbols: at white space if there is any, otherwise by
    // longest match against `known`, falling back to single characters.
    std::vector< std::string > split_symbols(const std::string & text,
                                             const std::vector< std::string > & known);

    // The symbols of an input.  ~ or ε alone is the empty word.  Spaces only
    // separate symbols, unless SPACE is in the alphabet.
    std::vector< std::string > parse_word(const std::string & text,
                                          const std::vector< std::string > & alphabet);

    std::vector< std::string > code_points(const std::string & utf8);
    std::string join(const std::vector< std::string > & v, const std::string & sep);
    // Concatenated if every symbol is one character, else separated by spaces.
    // The empty word is EPSILON.
    std::string word_text(const std::vector< std::string > & w);

    const char * kind_name(Kind kind);
}

#endif
