//=============================================================================
// grammar.h
//
// The formalisms that are text rather than pictures: context-free grammars
// and regular expressions.  Both are run by the automata library and broken
// up into steps here, so that the GUI can show how a word is generated (CFG)
// or consumed (regex).
//=============================================================================
#ifndef CORE_GRAMMAR_H
#define CORE_GRAMMAR_H

#include "model.h"

#include <string>
#include <vector>

namespace core
{
    // A tree for drawing: parse trees and syntax trees of regexes.
    struct TreeNode
    {
        std::string label;
        bool inner = false;                     // variable or operator
        int parent = -1;
        std::vector< int > children;
        int step = 0;                           // step at which the node appears
    };
    typedef std::vector< TreeNode > Tree;       // node 0 is the root

    //-------------------------------------------------------------------------
    // Context-free grammars
    //-------------------------------------------------------------------------
    // One line of a derivation: the sentential form as nodes of the tree.
    struct DerivationStep
    {
        std::vector< int > form;
        int expanded = -1;                      // node replaced to get here
        std::string rule;                       // the rule used, "S -> a S b"
    };

    struct Derivation
    {
        Tree tree;
        std::vector< DerivationStep > steps;
    };

    struct ShiftReduceStep
    {
        std::string stack, input, action;
    };

    struct GrammarRun
    {
        bool accepted = false;
        std::string summary;
        std::string start;                      // the start variable
        std::vector< std::string > input;
        Derivation leftmost, rightmost;         // empty if rejected
        // cyk[len - 1][i] = variables that derive the len symbols from i on
        std::vector< std::vector< std::string > > cyk;
        // SLR(1) parsing; slr_error says why the grammar has no SLR parser
        std::string slr_error;
        std::string slr_table;
        std::vector< ShiftReduceStep > slr_steps;
    };

    // spaced: symbols are separated by spaces ("E -> E + id"); otherwise every
    // character is a symbol of its own ("S -> aSb").
    GrammarRun run_grammar(const std::string & text, bool spaced, const std::string & input);

    // The grammar rewritten in the library's syntax (symbols separated by
    // spaces, rules one per line, ε for ~).
    std::string library_grammar(const std::string & text, bool spaced);

    //-------------------------------------------------------------------------
    // Regular expressions
    //-------------------------------------------------------------------------
    // After reading `consumed` symbols, `rest` describes what may still follow
    // (the Brzozowski derivative of the regex by the symbols read so far).
    struct RegexStep
    {
        int consumed = 0;
        std::string rest;
        bool nullable = false;                  // rest contains the empty word: accept here
    };

    struct RegexRun
    {
        bool accepted = false;
        std::string summary;
        std::vector< std::string > input;
        std::vector< RegexStep > steps;
    };

    // There are two ways to write a regex, because they give a different meaning
    // to . [ ] { } ^ $ and the space: the one of the textbooks, where these are
    // ordinary symbols, and the shorthand of most programming languages (\d,
    // [a-z], {3}, ...).  Both throw std::invalid_argument if the syntax is wrong.
    RegexRun run_regex(const std::string & text, const std::string & input, bool shorthand = false);
    // note: what the user should know about the regex, or nothing.  It also says
    // why the tree is empty.
    Tree regex_tree(const std::string & text, bool shorthand = false, std::string * note = nullptr);
    bool looks_like_shorthand(const std::string & text);

    // The regex rewritten in the library's syntax: ~ becomes ε, {} becomes ∅, and
    // characters outside ASCII become <...> symbols, since the library reads
    // byte by byte.  Throws std::invalid_argument if the syntax is wrong.
    std::string library_regex(const std::string & text);
    // The other way round: a regex printed by the library, to be shown (with
    // ε and ∅) or to be edited (with ~ and {}).
    std::string regex_text(const std::string & library_text, bool editable = false);
}

#endif
