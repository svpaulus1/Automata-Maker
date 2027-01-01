//=============================================================================
// bridge.h
//
// Everything that runs or converts a Machine by handing it to the automata
// library (third_party/Automata-Library).  The results are plain data that the GUI
// can step through.  The library's templates are only instantiated in
// bridge.cpp, which keeps the rest of the app quick to compile.
//=============================================================================
#ifndef CORE_BRIDGE_H
#define CORE_BRIDGE_H

#include "model.h"

namespace core
{
    // A move on the canvas: rules[rule] of the edge from -> to.
    struct Fired
    {
        int from, to, rule;
    };

    // One way a nondeterministic PDA can go on: one of its guesses.
    struct Branch
    {
        enum End
        {
            GOES_ON,
            ACCEPTS,
            REJECTS,                            // all input read, but not accepting
            STUCK,                              // no move fits
            REPEATS                             // leads only to where some branch has been
        };
        int state = -1;                         // id
        int consumed = 0;
        std::vector< std::string > stack;       // top first
        std::string move;                       // the move that led here, as text
        End end = GOES_ON;
        int parent = -1;                        // the branch of the step before that it comes from
        Fired fired = {-1, -1, -1};             // the move that led here
    };

    // One instantaneous description of a computation.
    struct Step
    {
        std::vector< int > active;              // ids of the current states
        std::vector< Fired > fired;             // the moves that led here
        std::string state;                      // the current state(s) as text
        std::string move;                       // the move that led here, as text
        int consumed = 0;                       // input symbols read so far
        std::vector< std::string > stack;       // PDA, top first
        std::vector< std::string > tape;        // TM: tape[0] is cell number origin
        long origin = 0;
        long head = 0;                          // TM: cell number of the head

        std::vector< int > waiting;             // SINGLE_MOVES: states that still have
                                                // to read the current symbol
        std::vector< Branch > branches;         // ALL_BRANCHES
    };

    // How a nondeterministic machine is shown.
    enum class View
    {
        NORMAL,         // NFA: one step per symbol.  PDA: a single run.
        SINGLE_MOVES,   // NFA: one step per move
        ALL_BRANCHES    // PDA: every run at once, one step per move
    };

    enum class Verdict { ACCEPTED, REJECTED, UNDECIDED };

    struct Trace
    {
        Verdict verdict = Verdict::REJECTED;
        std::string summary;                    // one sentence for the user
        std::vector< std::string > input;
        std::vector< Step > steps;              // may be empty (see summary)
        std::string output;                     // TM: the tape after halting
    };

    // Limits that keep the app responsive.
    const std::size_t TM_MAX_STEPS   = 1000000; // decide accept/reject
    const std::size_t TM_SHOWN_STEPS = 2000;    // steps kept for the animation
    const std::size_t MAX_WORD       = 200;     // symbols, for a PDA or CFG
    const std::size_t MAX_STATES     = 200;     // largest machine drawn
    const std::size_t MAX_RULES      = 3000;    // largest grammar made from a PDA

    // Run m on the input text.  Throws std::invalid_argument if m has a fatal
    // problem (see validate()).  The view changes the steps, not the verdict.
    Trace run(const Machine & m, const std::string & input, View view = View::NORMAL);

    // ALL_BRANCHES: the route of a branch, which is one branch for each step
    // from 0 to this one.
    std::vector< int > branch_route(const Trace & t, int step, int branch);

    // The library's printed form of the machine; for a DFA or NFA also the
    // shortest accepted words.
    std::string definition(const Machine & m);

    //-------------------------------------------------------------------------
    // Conversions.  All throw std::invalid_argument / std::runtime_error with
    // a message for the user.  Results are laid out and ready to draw.
    //-------------------------------------------------------------------------
    struct Conversion
    {
        Machine machine;
        std::string report;                     // what happened, e.g. new names
    };

    Conversion dfa_to_nfa(const Machine & m);
    Conversion nfa_to_dfa(const Machine & m);       // subset construction
    Conversion minimize(const Machine & m);
    Conversion complement(const Machine & m);
    Conversion complete(const Machine & m);         // make the trap state visible
    Conversion renumber(const Machine & m);         // q0, q1, ... from the start
    std::string fa_to_regex(const Machine & m);     // state elimination

    Conversion regex_to_nfa(const std::string & regex, bool shorthand = false);     // Thompson
    Conversion regex_to_dfa(const std::string & regex, bool shorthand = false);     // minimal DFA
    Conversion grammar_to_pda(const std::string & text, bool spaced);

    // The triple construction.  The variables have names like [p,X,q], so the
    // symbols of the text are separated by spaces.
    struct GrammarText
    {
        std::string text;
        std::string report;                     // what the variables stand for
    };
    GrammarText pda_to_grammar(const Machine & m);
}

#endif
