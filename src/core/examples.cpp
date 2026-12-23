#include "examples.h"
#include "layout.h"

#include <algorithm>

namespace core
{
namespace
{
    struct Arrow { const char * from, * to, * rules; };

    // The first state is the start state.
    Machine build(Kind kind, const std::vector< std::string > & states,
                  const std::vector< std::string > & accepting,
                  const std::vector< Arrow > & arrows,
                  const std::vector< std::string > & alphabet = {})
    {
        Machine m;
        m.kind = kind;
        m.alphabet = alphabet;
        for (const std::string & q : states)
            m.add_state(0, 0, std::count(accepting.begin(), accepting.end(), q) > 0, q);
        for (const Arrow & a : arrows)
            m.edges.push_back({m.state_named(a.from)->id, m.state_named(a.to)->id,
                               parse_rules(m, a.rules)});
        auto_layout(m);
        return m;
    }
}

std::vector< MachineExample > machine_examples(Kind kind)
{
    switch (kind)
    {
        case Kind::DFA:
            return {
                {"Binary numbers divisible by 3",
                 build(kind, {"r0", "r1", "r2"}, {"r0"},
                       {{"r0", "r0", "0"}, {"r0", "r1", "1"}, {"r1", "r0", "1"},
                        {"r1", "r2", "0"}, {"r2", "r1", "0"}, {"r2", "r2", "1"}}),
                 "10010"},
                {"Even number of a's",
                 build(kind, {"even", "odd"}, {"even"},
                       {{"even", "odd", "a"}, {"odd", "even", "a"},
                        {"even", "even", "b"}, {"odd", "odd", "b"}}),
                 "abba"},
                {"Contains abb",
                 build(kind, {"q0", "q1", "q2", "q3"}, {"q3"},
                       {{"q0", "q0", "b"}, {"q0", "q1", "a"}, {"q1", "q1", "a"},
                        {"q1", "q2", "b"}, {"q2", "q1", "a"}, {"q2", "q3", "b"},
                        {"q3", "q3", "a, b"}}),
                 "aababba"},
                {"With equivalent states (try Minimize)",
                 build(kind, {"A", "B", "C", "D", "E", "F"}, {"C", "D", "E"},
                       {{"A", "B", "0"}, {"A", "C", "1"}, {"B", "A", "0"}, {"B", "D", "1"},
                        {"C", "E", "0"}, {"C", "F", "1"}, {"D", "E", "0"}, {"D", "F", "1"},
                        {"E", "E", "0"}, {"E", "F", "1"}, {"F", "F", "0, 1"}}),
                 "0100"}};
        case Kind::NFA:
            return {
                {"Ends in 01",
                 build(kind, {"q0", "q1", "q2"}, {"q2"},
                       {{"q0", "q0", "0, 1"}, {"q0", "q1", "0"}, {"q1", "q2", "1"}}),
                 "1001"},
                {"a* or b* (with ε-moves)",
                 build(kind, {"s", "a*", "b*"}, {"a*", "b*"},
                       {{"s", "a*", "ε"}, {"s", "b*", "ε"}, {"a*", "a*", "a"},
                        {"b*", "b*", "b"}}),
                 "aaa"},
                {"Third symbol from the end is a",
                 build(kind, {"q0", "q1", "q2", "q3"}, {"q3"},
                       {{"q0", "q0", "a, b"}, {"q0", "q1", "a"}, {"q1", "q2", "a, b"},
                        {"q2", "q3", "a, b"}}),
                 "babb"}};
        case Kind::PDA:
        {
            Machine balanced = build(kind, {"q"}, {},
                                     {{"q", "q", "(, Z -> ( Z; (, ( -> ( (; ), ( -> ε; ε, Z -> ε"}});
            balanced.empty_stack = true;
            return {
                {"0ⁿ1ⁿ",
                 build(kind, {"q0", "q1", "q2"}, {"q2"},
                       {{"q0", "q0", "0, Z -> X Z; 0, X -> X X"}, {"q0", "q1", "1, X -> ε"},
                        {"q1", "q1", "1, X -> ε"}, {"q1", "q2", "ε, Z -> Z"}}),
                 "000111"},
                {"Even-length palindromes (nondeterministic)",
                 build(kind, {"push", "pop", "done"}, {"done"},
                       {{"push", "push", "0, ε -> 0; 1, ε -> 1"}, {"push", "pop", "ε, ε -> ε"},
                        {"pop", "pop", "0, 0 -> ε; 1, 1 -> ε"}, {"pop", "done", "ε, Z -> Z"}}),
                 "0110"},
                {"Balanced parentheses (empty stack)", balanced, "(()())"}};
        }
        case Kind::TM:
        {
            Machine beaver = build(kind, {"A", "B", "H"}, {"H"},
                                   {{"A", "B", "0 -> 1, R; 1 -> 1, L"}, {"B", "A", "0 -> 1, L"},
                                    {"B", "H", "1 -> 1, R"}}, {"1"});
            beaver.blank = "0";
            return {
                {"0ⁿ1ⁿ",
                 build(kind, {"q0", "q1", "q2", "q3", "q4"}, {"q4"},
                       {{"q0", "q1", "0 -> X, R"}, {"q1", "q1", "0 -> 0, R; Y -> Y, R"},
                        {"q1", "q2", "1 -> Y, L"}, {"q2", "q2", "0 -> 0, L; Y -> Y, L"},
                        {"q2", "q0", "X -> X, R"}, {"q0", "q3", "Y -> Y, R"},
                        {"q3", "q3", "Y -> Y, R"}, {"q3", "q4", "B -> B, R"}}, {"0", "1"}),
                 "0011"},
                {"Binary increment",
                 build(kind, {"right", "carry", "done"}, {"done"},
                       {{"right", "right", "0 -> 0, R; 1 -> 1, R"}, {"right", "carry", "B -> B, L"},
                        {"carry", "carry", "1 -> 0, L"}, {"carry", "done", "0 -> 1, L; B -> 1, L"}},
                       {"0", "1"}),
                 "1011"},
                {"Busy beaver (starts on an empty tape)", beaver, ""}};
        }
    }
    return {};
}

std::vector< TextExample > grammar_examples()
{
    return {
        {"aⁿbⁿ", "S -> aSb | ε", "aaabbb", false},
        {"Balanced parentheses", "S -> (S)S | ε", "(())()", false},
        {"Arithmetic expressions", "E -> E + T | T\nT -> T * F | F\nF -> ( E ) | id",
         "id * ( id + id )", true},
        {"Palindromes", "S -> aSa | bSb | a | b | ε", "abbabba", false},
        {"Tiny English", "S -> NP VP\nNP -> Det N\nVP -> V NP | V\nDet -> the | a\n"
         "N -> cat | dog | robot\nV -> chased | slept", "the robot chased a cat", true}};
}

std::vector< TextExample > regex_examples()
{
    return {
        {"Ends in abb", "(a|b)*abb", "ababb", false},
        {"Even number of a's", "(b*ab*a)*b*", "abba", false},
        {"Signed integers", "(\\+|-)?(0|1|2|3|4|5|6|7|8|9)+", "-42", false},
        {"Whole words as symbols", "<if> <cond> <then> (<stmt>)+ <fi>", "if cond then stmt stmt fi", false}};
}
}
