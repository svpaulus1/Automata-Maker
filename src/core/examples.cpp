#include "examples.h"
#include "layout.h"

#include <algorithm>

namespace core
{
namespace
{
    struct Arrow { const char * from, * to, * rules; };

    // The first state is the start state.
    Machine build(Kind kind, const std::string & description,
                  const std::vector< std::string > & states,
                  const std::vector< std::string > & accepting,
                  const std::vector< Arrow > & arrows,
                  const std::vector< std::string > & alphabet = {})
    {
        Machine m;
        m.kind = kind;
        m.description = description;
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
                 build(kind, "Accepts binary numbers that are divisible by 3, such as 0, 11 (three) and 10010 "
                       "(eighteen).\n\n"
                       "The state is the remainder of the number read so far: r0, r1 or r2. Reading another "
                       "digit doubles the number and adds the digit, so remainder r becomes 2r + digit, again "
                       "modulo 3.",
                       {"r0", "r1", "r2"}, {"r0"},
                       {{"r0", "r0", "0"}, {"r0", "r1", "1"}, {"r1", "r0", "1"},
                        {"r1", "r2", "0"}, {"r2", "r1", "0"}, {"r2", "r2", "1"}}),
                 "10010"},
                {"Even number of a's",
                 build(kind, "Accepts words over a and b with an even number of a's. Zero counts as even, so the "
                       "empty word is accepted.\n\n"
                       "Every a switches between the two states; a b changes nothing.",
                       {"even", "odd"}, {"even"},
                       {{"even", "odd", "a"}, {"odd", "even", "a"},
                        {"even", "even", "b"}, {"odd", "odd", "b"}}),
                 "abba"},
                {"Contains abb",
                 build(kind, "Accepts words that have abb somewhere in them.\n\n"
                       "The state says how much of abb was just read: nothing (q0), a (q1), ab (q2) or all of "
                       "it (q3). Once abb was found, the machine stays in q3.",
                       {"q0", "q1", "q2", "q3"}, {"q3"},
                       {{"q0", "q0", "b"}, {"q0", "q1", "a"}, {"q1", "q1", "a"},
                        {"q1", "q2", "b"}, {"q2", "q1", "a"}, {"q2", "q3", "b"},
                        {"q3", "q3", "a, b"}}),
                 "aababba"},
                {"With equivalent states (try Minimize)",
                 build(kind, "Accepts words over 0 and 1 with exactly one 1.\n\n"
                       "It has more states than it needs: A and B do the same, and so do C, D and E. Press "
                       "Minimize to merge them.",
                       {"A", "B", "C", "D", "E", "F"}, {"C", "D", "E"},
                       {{"A", "B", "0"}, {"A", "C", "1"}, {"B", "A", "0"}, {"B", "D", "1"},
                        {"C", "E", "0"}, {"C", "F", "1"}, {"D", "E", "0"}, {"D", "F", "1"},
                        {"E", "E", "0"}, {"E", "F", "1"}, {"F", "F", "0, 1"}}),
                 "0100"},
                {"Names in a program (ranges)",
                 build(kind, "Accepts names as most programming languages allow them, such as x2 or max_value: "
                       "letters, digits and _, but no digit at the beginning.\n\n"
                       "a..z on an arrow is short for 26 moves, one for each letter. Double-click a label to see "
                       "what was typed. In \"name\" every symbol is allowed; \"no\" is a trap.",
                       {"start", "name", "no"}, {"name"},
                       {{"start", "name", "a..z, A..Z, _"}, {"start", "no", "0..9"},
                        {"name", "name", "a..z, A..Z, 0..9, _"}, {"no", "no", "a..z, A..Z, 0..9, _"}}),
                 "max_value"}};
        case Kind::NFA:
            return {
                {"Ends in 01",
                 build(kind, "Accepts binary words that end in 01.\n\n"
                       "While it reads, the machine guesses which 0 is the second to last symbol and moves to "
                       "q1 there. Press To DFA to see the same language without guessing.",
                       {"q0", "q1", "q2"}, {"q2"},
                       {{"q0", "q0", "0, 1"}, {"q0", "q1", "0"}, {"q1", "q2", "1"}}),
                 "1001"},
                {"a* or b* (with ε-moves)",
                 build(kind, "Accepts words that consist only of a's or only of b's, and the empty word.\n\n"
                       "The two ε-moves choose, before anything is read, which of the two loops to use.",
                       {"s", "a*", "b*"}, {"a*", "b*"},
                       {{"s", "a*", "~"}, {"s", "b*", "~"}, {"a*", "a*", "a"},
                        {"b*", "b*", "b"}}),
                 "aaa"},
                {"Third symbol from the end is a",
                 build(kind, "Accepts words over a and b whose third symbol from the end is an a.\n\n"
                       "The machine guesses which a that is and then counts two more symbols. A DFA has to "
                       "remember the last three symbols instead: press To DFA to see its 8 states.",
                       {"q0", "q1", "q2", "q3"}, {"q3"},
                       {{"q0", "q0", "a, b"}, {"q0", "q1", "a"}, {"q1", "q2", "a, b"},
                        {"q2", "q3", "a, b"}}),
                 "babb"}};
        case Kind::PDA:
        {
            Machine balanced = build(kind,
                       "Accepts parentheses that are balanced, such as (()()).\n\n"
                       "Every ( is put on the stack and every ) takes one off. When only Z is left it can be "
                       "removed too, and an empty stack accepts.",
                       {"q"}, {},
                                     {{"q", "q", "(, Z -> ( Z; (, ( -> ( (; ), ( -> ~; ~, Z -> ~"}});
            balanced.empty_stack = true;
            return {
                {"0ⁿ1ⁿ",
                 build(kind, "Accepts words with some 0s followed by equally many 1s, such as 000111.\n\n"
                       "q0 puts an X on the stack for every 0, and q1 takes one off for every 1. If Z is on top "
                       "at the end, there were as many 1s as 0s.",
                       {"q0", "q1", "q2"}, {"q2"},
                       {{"q0", "q0", "0, Z -> X Z; 0, X -> X X"}, {"q0", "q1", "1, X -> ~"},
                        {"q1", "q1", "1, X -> ~"}, {"q1", "q2", "~, Z -> Z"}}),
                 "000111"},
                {"Even-length palindromes (nondeterministic)",
                 build(kind, "Accepts binary words of even length that read the same backwards, such as 0110.\n\n"
                       "The machine puts the first half on the stack and compares the second half with it. It "
                       "cannot see where the middle is, so it guesses: try \"Show all guesses at once\" on the "
                       "Steps page.",
                       {"push", "pop", "done"}, {"done"},
                       {{"push", "push", "0, ~ -> 0; 1, ~ -> 1"}, {"push", "pop", "~, ~ -> ~"},
                        {"pop", "pop", "0, 0 -> ~; 1, 1 -> ~"}, {"pop", "done", "~, Z -> Z"}}),
                 "0110"},
                {"Balanced parentheses (empty stack)", balanced, "(()())"},
                {"Palindromes of letters (ranges)",
                 build(kind, "Accepts words that read the same backwards, such as racecar.\n\n"
                       "a..z, ~ -> a..z is short for 26 moves: whatever letter is read goes on the stack. In "
                       "a..z, a..z -> ~ both ranges are the same letter, so the machine only goes on if "
                       "the letter that it reads is on top. The move in the middle skips the middle letter, or nothing if "
                       "the length is even.",
                       {"push", "pop", "done"}, {"done"},
                       {{"push", "push", "a..z, ~ -> a..z"}, {"push", "pop", "~, ~ -> ~; a..z, ~ -> ~"},
                        {"pop", "pop", "a..z, a..z -> ~"}, {"pop", "done", "~, Z -> Z"}}),
                 "racecar"}};
        }
        case Kind::TM:
        {
            Machine beaver = build(kind,
                       "The busy beaver with two working states: started on an empty tape, it writes as many 1s "
                       "as a machine of this size can before it halts, which is four.\n\n"
                       "The blank is 0 here. Leave the input empty.",
                       {"A", "B", "H"}, {"H"},
                                   {{"A", "B", "0 -> 1, R; 1 -> 1, L"}, {"B", "A", "0 -> 1, L"},
                                    {"B", "H", "1 -> 1, R"}}, {"1"});
            beaver.blank = "0";
            Machine capitals = build(kind,
                       "Replaces small letters by capital letters. The answer is on the tape when the machine "
                       "halts.\n\n"
                       "a..z -> A..Z, R is short for 26 moves: a becomes A, b becomes B and so on. "
                       "A..Z, 0..9, _ -> R goes past everything that can stay.\n\n"
                       "The blank is # here, because B is a letter.",
                       {"write", "done"}, {"done"},
                                     {{"write", "write", "a..z -> A..Z, R; A..Z, 0..9, _ -> R"},
                                      {"write", "done", "# -> N"}},
                                     parse_alphabet(kind, "a..z, A..Z, 0..9, _"));
            capitals.blank = "#";
            return {
                {"0ⁿ1ⁿ",
                 build(kind, "Accepts words with some 0s followed by equally many 1s, such as 0011.\n\n"
                       "Each round marks the first 0 with X and the first 1 with Y. When no 0 is left, q3 "
                       "checks that no 1 is left either.",
                       {"q0", "q1", "q2", "q3", "q4"}, {"q4"},
                       {{"q0", "q1", "0 -> X, R"}, {"q1", "q1", "0 -> 0, R; Y -> Y, R"},
                        {"q1", "q2", "1 -> Y, L"}, {"q2", "q2", "0 -> 0, L; Y -> Y, L"},
                        {"q2", "q0", "X -> X, R"}, {"q0", "q3", "Y -> Y, R"},
                        {"q3", "q3", "Y -> Y, R"}, {"q3", "q4", "B -> B, R"}}, {"0", "1"}),
                 "0011"},
                {"Binary increment",
                 build(kind, "Adds 1 to a binary number: 1011 becomes 1100. The answer is on the tape when the "
                       "machine halts.\n\n"
                       "\"right\" goes to the last digit. \"carry\" turns 1s into 0s from right to left, until "
                       "it finds a 0 or a blank to turn into 1.",
                       {"right", "carry", "done"}, {"done"},
                       {{"right", "right", "0 -> 0, R; 1 -> 1, R"}, {"right", "carry", "B -> B, L"},
                        {"carry", "carry", "1 -> 0, L"}, {"carry", "done", "0 -> 1, L; B -> 1, L"}},
                       {"0", "1"}),
                 "1011"},
                {"Busy beaver (starts on an empty tape)", beaver, ""},
                {"Capital letters (ranges)", capitals, "my_file2"}};
        }
    }
    return {};
}

std::vector< TextExample > grammar_examples()
{
    return {
        {"aⁿbⁿ", "S -> aSb | ~", "aaabbb", false,
         "Generates some a's followed by equally many b's: every step adds one of each. No finite "
         "automaton accepts this language."},
        {"Balanced parentheses", "S -> (S)S | ~", "(())()", false,
         "Generates balanced parentheses: a pair with something balanced inside, followed by "
         "something balanced."},
        {"Arithmetic expressions", "E -> E + T | T\nT -> T * F | F\nF -> ( E ) | id",
         "id * ( id + id )", true,
         "Generates sums and products of id with parentheses.\n\n"
         "E is an expression, T a term and F a factor. The tree shows that * binds stronger than "
         "+, and that both group from the left."},
        {"Palindromes", "S -> aSa | bSb | a | b | ~", "abbabba", false,
         "Generates words over a and b that read the same backwards. Each step adds the same "
         "symbol at both ends."},
        {"Tiny English", "S -> NP VP\nNP -> Det N\nVP -> V NP | V\nDet -> the | a\n"
         "N -> cat | dog | robot\nV -> chased | slept", "the robot chased a cat", true,
         "Generates simple English sentences: a noun phrase (NP) followed by a verb phrase (VP). "
         "Here the symbols are whole words."}};
}

std::vector< TextExample > regex_examples()
{
    return {
        {"Ends in abb", "(a|b)*abb", "ababb", false,
         "Matches words over a and b that end in abb."},
        {"Even number of a's", "(b*ab*a)*b*", "abba", false,
         "Matches words over a and b with an even number of a's. Every round of the first loop "
         "reads two of them."},
        {"Signed integers", "(\\+|-)?(0|1|2|3|4|5|6|7|8|9)+", "-42", false,
         "Matches whole numbers with an optional sign: an optional + or -, then at least one "
         "digit. The backslash makes + an ordinary character."},
        {"Whole words as symbols", "<if> <cond> <then> (<stmt>)+ <fi>", "if cond then stmt stmt fi", false,
         "Matches an if statement whose symbols are whole words: if, a condition, then, one or "
         "more statements, and fi.\n\n"
         "In < > a word counts as one symbol. In the input, the words are separated by spaces."},
        {"Phone number (shorthand)", R"(^\(?\d{3}\)?[-.\s]?\d{3}[-.\s]?\d{4}$)", "(555) 123-4567", false,
         "Matches US phone numbers such as 5551234567, 555-123-4567 and (555) 123-4567.\n\n"
         "\\(? is an optional parenthesis, \\d{3} three digits, and [-.\\s]? an optional hyphen, dot or space. "
         "^ and $ are the beginning and the end; they change nothing here, because the whole input has to match anyway.\n\n"
         "The parentheses do not have to come in pairs: (555-123-4567 matches too.", true},
        {"Time of day (shorthand)", R"(([01]\d|2[0-3]):[0-5]\d)", "23:59", false,
         "Matches the times from 00:00 to 23:59. After a 0 or 1 any digit can follow, after a 2 only 0 to 3.\n\n"
         "To minimal DFA shows this as a picture: the paths for 0 or 1 and for 2 separate and meet again at the colon.", true}};
}
}
