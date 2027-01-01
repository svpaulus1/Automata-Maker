//=============================================================================
// test_core.cpp -- GoogleTest tests of src/core (no GUI, no Qt)
//=============================================================================
#include "bridge.h"
#include "examples.h"
#include "grammar.h"
#include "latex.h"
#include "layout.h"

#include "CFG.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <regex>
#include <set>
#include <tuple>

using namespace core;

static bool accepts(const Machine & m, const std::string & w)
{
    return run(m, w).verdict == Verdict::ACCEPTED;
}

static std::vector< std::string > words(const std::string & alphabet, std::size_t n)
{
    std::vector< std::string > v{""};
    for (std::size_t i = 0; i < v.size(); ++i)
        if (v[i].size() < n)
            for (char c : alphabet) v.push_back(v[i] + c);
    return v;
}

static Machine random_machine(std::mt19937 & rng, Kind kind)
{
    Machine m;
    m.kind = kind;
    m.alphabet = {"a", "b"};
    const int n = 1 + int(rng() % 5);
    for (int i = 0; i < n; ++i) m.add_state(0, 0, rng() % 3 == 0);
    for (int q = 0; q < n; ++q)
        for (const char * a : {"a", "b", ""})
        {
            if (kind == Kind::DFA && !*a) continue;
            for (int k = kind == Kind::DFA ? 1 : int(rng() % 3); k > 0; --k)
            {
                if (rng() % 4 == 0) continue;               // leave some out
                const int p = int(rng() % n);
                if (!m.edge(q, p)) m.edges.push_back({q, p, {}});
                Rule r;
                r.read = a;
                auto & rules = m.edge(q, p)->rules;
                if (std::find(rules.begin(), rules.end(), r) == rules.end()) rules.push_back(r);
            }
        }
    return m;
}

//-----------------------------------------------------------------------------
TEST(Model, RulesParseAndPrint)
{
    Machine m;
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "a,b  c, a")), "a, b, c");
    EXPECT_ANY_THROW(parse_rules(m, "ε"));
    EXPECT_ANY_THROW(parse_rules(m, "  "));
    m.kind = Kind::NFA;
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "a eps")), "a, ~");
    EXPECT_EQ(parse_rules(m, "").at(0).read, "");

    m.kind = Kind::PDA;
    m.bottom = "Z0";
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "0, Z0 -> XZ0 ; 1,X/ε\neps, X → Y, X")),
             "0, Z0 → X Z0\n1, X → ~\n~, X → YX");
    EXPECT_ANY_THROW(parse_rules(m, "0 -> X"));
    EXPECT_ANY_THROW(parse_rules(m, "0, -> X"));
    EXPECT_ANY_THROW(parse_rules(m, "nonsense"));

    m.kind = Kind::TM;
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "0 -> X, R; 1/1,l; Y -> R")),
             "0 → X, R\n1 → 1, L\nY → Y, R");
    EXPECT_ANY_THROW(parse_rules(m, "0 -> X"));
    EXPECT_ANY_THROW(parse_rules(m, "0 -> X, Q"));
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "0 -> X, N; 1 -> X, n; X -> Y, S; Y -> Z, s; Z -> N")),
              "0, 1 → X, N\nX → Y, N\nY, Z → Z, N");

    // what is shown can be typed back in
    for (Kind kind : {Kind::DFA, Kind::NFA, Kind::PDA, Kind::TM})
        for (const MachineExample & ex : machine_examples(kind))
            for (const Edge & e : ex.machine.edges)
                EXPECT_TRUE(parse_rules(ex.machine, rules_text(kind, e.rules)) == e.rules);

    EXPECT_EQ(join(split_symbols("if cond", {}), "|"), "if|cond");
    EXPECT_EQ(join(split_symbols("abéc", {"ab"}), "|"), "ab|é|c");
}

TEST(Model, ValidateFindsProblems)
{
    auto fatal = [](const Machine & m)
    {
        for (const Problem & p : validate(m)) if (p.fatal) return true;
        return false;
    };
    Machine m;
    EXPECT_TRUE(fatal(m));
    const int p = m.add_state(0, 0), q = m.add_state(0, 0, true);
    EXPECT_EQ(m.start, p);
    EXPECT_TRUE(!fatal(m));
    m.edges.push_back({p, q, parse_rules(m, "a")});
    m.edges.push_back({p, p, parse_rules(m, "a")});
    EXPECT_TRUE(fatal(m));                                        // nondeterministic
    EXPECT_ANY_THROW(run(m, "a"));
    m.kind = Kind::NFA;
    EXPECT_TRUE(!fatal(m));
    EXPECT_TRUE(accepts(m, "aaa"));
    m.state(q)->name = m.state(p)->name;
    EXPECT_TRUE(fatal(m));                                        // duplicate name
    m.remove_state(p);
    EXPECT_TRUE(fatal(m));                                        // no start state
    EXPECT_TRUE(m.edges.empty());
    for (Kind kind : {Kind::DFA, Kind::NFA, Kind::PDA, Kind::TM})
        for (const MachineExample & ex : machine_examples(kind)) EXPECT_TRUE(validate(ex.machine).empty());
}

// Every fired move must exist and connect consecutive steps.
static void check_trace(const Machine & m, const Trace & t)
{
    for (std::size_t i = 0; i < t.steps.size(); ++i)
    {
        const Step & s = t.steps[i];
        for (int q : s.active) EXPECT_TRUE(m.state(q));
        for (const Fired & f : s.fired)
        {
            const Edge * e = m.edge(f.from, f.to);
            EXPECT_TRUE(e && f.rule >= 0 && f.rule < int(e->rules.size()));
        }
        if (i > 0 && !s.active.empty() && m.kind != Kind::NFA)
        {
            EXPECT_EQ(s.fired.size(), std::size_t(1));
        }
    }
}

TEST(Examples, AllAccepted)
{
    for (Kind kind : {Kind::DFA, Kind::NFA, Kind::PDA, Kind::TM})
        for (const MachineExample & ex : machine_examples(kind))
        {
            const Trace t = run(ex.machine, ex.input);
            EXPECT_TRUE(t.verdict == Verdict::ACCEPTED);
            EXPECT_TRUE(!t.steps.empty());
            check_trace(ex.machine, t);
            EXPECT_TRUE(!definition(ex.machine).empty());
        }
    for (const TextExample & ex : grammar_examples())
        EXPECT_TRUE(run_grammar(ex.text, ex.spaced, ex.input).accepted);
    for (const TextExample & ex : regex_examples())
        EXPECT_TRUE(run_regex(ex.text, ex.input, ex.shorthand).accepted);
}

TEST(Run, FiniteAutomatonTraces)
{
    Machine m;                                              // a*b, incomplete
    const int p = m.add_state(0, 0), q = m.add_state(0, 0, true);
    m.edges.push_back({p, p, parse_rules(m, "a")});
    m.edges.push_back({p, q, parse_rules(m, "b")});
    Trace t = run(m, "aab");
    EXPECT_TRUE(t.verdict == Verdict::ACCEPTED);
    EXPECT_EQ(t.steps.size(), std::size_t(4));
    EXPECT_EQ(t.steps[3].state, "q1");
    t = run(m, "abab");
    EXPECT_TRUE(t.verdict == Verdict::REJECTED);
    EXPECT_EQ(t.steps.size(), std::size_t(4));               // stops when stuck
    EXPECT_EQ(t.steps.back().state, "stuck");
    EXPECT_EQ(t.summary, "q1 has no move on a.");
    t = run(m, "axb");
    EXPECT_TRUE(t.steps.empty());
    EXPECT_EQ(t.summary, "x is not in the input alphabet {a, b}.");
    EXPECT_TRUE(run(m, "ε").input.empty());

    const Machine n = machine_examples(Kind::NFA)[1].machine;
    t = run(n, "ab");
    EXPECT_EQ(t.steps[0].state, "{a*, b*, s}");
    EXPECT_EQ(t.steps[0].fired.size(), std::size_t(2));      // the ε-moves
    EXPECT_EQ(t.steps.back().state, "Null");
    EXPECT_TRUE(definition(n).find("ε, a, b, aa, bb") != std::string::npos);
}

TEST(Convert, PreservesLanguage)
{
    std::mt19937 rng(7);
    const auto W = words("ab", 6);
    for (int round = 0; round < 60; ++round)
    {
        const Machine d = random_machine(rng, Kind::DFA), n = random_machine(rng, Kind::NFA);
        const Machine d2 = minimize(d).machine, d3 = complement(d).machine;
        const Machine n2 = dfa_to_nfa(d).machine, n3 = nfa_to_dfa(n).machine;
        const Machine n4 = renumber(n).machine, d4 = complete(d).machine;
        const Machine r1 = regex_to_dfa(fa_to_regex(d)).machine;
        const std::string rx = fa_to_regex(n);
        EXPECT_TRUE(d2.states.size() <= d.states.size() + 1);
        for (const std::string & w : W)
        {
            const bool in_d = accepts(d, w), in_n = accepts(n, w);
            EXPECT_EQ(accepts(d2, w), in_d) << "d2 on " << w;
            EXPECT_EQ(accepts(d3, w), !in_d) << "d3 on " << w;
            EXPECT_EQ(accepts(d4, w), in_d) << "d4 on " << w;
            EXPECT_EQ(accepts(n2, w), in_d) << "n2 on " << w;
            EXPECT_EQ(accepts(n3, w), in_n) << "n3 on " << w;
            EXPECT_EQ(accepts(n4, w), in_n) << "n4 on " << w;
            EXPECT_EQ(accepts(r1, w), in_d) << "r1 on " << w;
            EXPECT_EQ(run_regex(rx, w).accepted, in_n) << rx << " on " << w;
        }
        for (const std::string w : {"", "ab", "abba"})
        {
            check_trace(d, run(d, w));
            check_trace(n, run(n, w));
        }
    }
}

TEST(Convert, KnownResultsAndLimits)
{
    EXPECT_EQ(minimize(machine_examples(Kind::DFA)[3].machine).machine.states.size(), std::size_t(3));
    EXPECT_EQ(regex_to_dfa("(a|b)*abb").machine.states.size(), std::size_t(4));
    for (const TextExample & ex : regex_examples())
    {
        const Machine n = regex_to_nfa(ex.text, ex.shorthand).machine, d = regex_to_dfa(ex.text, ex.shorthand).machine;
        EXPECT_TRUE(accepts(n, ex.input));
        EXPECT_TRUE(accepts(d, ex.input));
        EXPECT_EQ(accepts(d, ""), run_regex(ex.text, "", ex.shorthand).accepted);
    }
    EXPECT_ANY_THROW(regex_to_dfa("(a|b"));
    std::string blowup = "(a|b)*a";
    for (int i = 0; i < 16; ++i) blowup += "(a|b)";
    EXPECT_ANY_THROW(regex_to_dfa(blowup));                     // 2^17 subsets
}

TEST(Run, PushdownAutomata)
{
    for (const std::string & w : words("01", 8))
    {
        const std::size_t n = w.size() / 2;
        const bool anbn = !w.empty() && w == std::string(n, '0') + std::string(n, '1');
        const bool pal = w.size() % 2 == 0 && w == std::string(w.rbegin(), w.rend());
        EXPECT_EQ(accepts(machine_examples(Kind::PDA)[0].machine, w), anbn);
        EXPECT_EQ(accepts(machine_examples(Kind::PDA)[1].machine, w), pal);
        for (int i : {0, 1})
        {
            const Machine m = machine_examples(Kind::PDA)[i].machine;
            check_trace(m, run(m, w));
        }
    }
    const Trace t = run(machine_examples(Kind::PDA)[0].machine, "0011");
    EXPECT_EQ(join(t.steps[2].stack, ""), "XXZ");
    EXPECT_EQ(t.steps[3].move, "1, X → ε");
    EXPECT_EQ(run(machine_examples(Kind::PDA)[0].machine, "0010").steps.back().consumed, 3);

    // pushes forever on ε; must still decide
    Machine loop;
    loop.kind = Kind::PDA;
    const int q = loop.add_state(0, 0);
    loop.add_state(0, 0, true);
    loop.edges.push_back({q, q, parse_rules(loop, "ε, ε -> X; a, X -> ε")});
    EXPECT_TRUE(run(loop, "a").verdict == Verdict::REJECTED);
}

TEST(Run, TuringMachines)
{
    const Machine inc = machine_examples(Kind::TM)[1].machine;
    for (int n = 0; n < 40; ++n)
    {
        std::string s, t;
        for (int x = n; x > 0 || s.empty(); x /= 2) s = char('0' + x % 2) + s;
        for (int x = n + 1; x > 0; x /= 2) t = char('0' + x % 2) + t;
        const Trace r = run(inc, s);
        EXPECT_EQ(r.output, t);
        check_trace(inc, r);
        // consecutive tapes agree everywhere except under the head
        for (std::size_t i = 1; i < r.steps.size(); ++i)
        {
            const Step & a = r.steps[i - 1], & b = r.steps[i];
            EXPECT_EQ(std::abs(a.head - b.head), 1L);
            auto cell = [&](const Step & x, long c)
            {
                const long k = c - x.origin;
                return k >= 0 && k < long(x.tape.size()) ? x.tape[k] : inc.blank;
            };
            for (long c = -3; c < 10; ++c)
            {
                if (c != a.head) { EXPECT_EQ(cell(a, c), cell(b, c)); }
            }
        }
    }
    EXPECT_EQ(run(machine_examples(Kind::TM)[2].machine, "").output, "1111");

    Machine loop;
    loop.kind = Kind::TM;
    const int q = loop.add_state(0, 0);
    loop.edges.push_back({q, q, parse_rules(loop, "# -> X, R")});
    const Trace t = run(loop, "");
    EXPECT_TRUE(t.verdict == Verdict::UNDECIDED);
    EXPECT_EQ(t.steps.size(), TM_SHOWN_STEPS + 1);
    loop.alphabet = {"#"};
    EXPECT_ANY_THROW(run(loop, ""));
}

// The blank is # unless the user chooses another symbol.
TEST(Run, TheBlankOfATuringMachine)
{
    Machine m;                                              // changes every letter to B and halts on the blank
    m.kind = Kind::TM;
    const int p = m.add_state(0, 0), q = m.add_state(150, 0);
    m.start = p;
    m.state(q)->accepting = true;
    m.edges.push_back({p, p, parse_rules(m, "a, b, B -> B, R")});
    m.edges.push_back({p, q, parse_rules(m, "# -> N")});
    EXPECT_EQ(m.blank, "#");
    EXPECT_EQ(join(input_alphabet(m), " "), "B a b");
    const Trace t = run(m, "aBb");
    EXPECT_TRUE(t.verdict == Verdict::ACCEPTED);
    EXPECT_EQ(t.output, "BBB");
    EXPECT_NE(definition(m).find("#"), std::string::npos);

    // # in the input needs another blank, and the message says so
    EXPECT_NE(run(m, "a#b").summary.find("choose another blank"), std::string::npos);
    m.blank = "_";
    m.edges[0].rules = parse_rules(m, "a, b, # -> R");
    m.edges[1].rules = parse_rules(m, "_ -> N");
    EXPECT_TRUE(run(m, "a#b").verdict == Verdict::ACCEPTED);
}

// N: the head stays where it is.
TEST(Run, TuringMachinesThatStay)
{
    Machine m;                                              // replaces a by b, then b by c
    m.kind = Kind::TM;
    m.alphabet = {"a"};
    const int p = m.add_state(0, 0), q = m.add_state(150, 0), r = m.add_state(300, 0);
    m.start = p;
    m.state(r)->accepting = true;
    m.edges.push_back({p, q, parse_rules(m, "a -> b, N")});
    m.edges.push_back({q, r, parse_rules(m, "b -> c, R")});
    const Trace t = run(m, "aa");
    EXPECT_TRUE(t.verdict == Verdict::ACCEPTED);
    EXPECT_EQ(t.output, "ca");
    ASSERT_EQ(t.steps.size(), 3u);
    EXPECT_EQ(t.steps[0].head, 0);
    EXPECT_EQ(t.steps[1].head, 0);
    EXPECT_EQ(t.steps[1].tape.at(std::size_t(-t.steps[1].origin)), "b");
    EXPECT_EQ(t.steps[2].head, 1);
    EXPECT_EQ(t.steps[1].move, "a → b, N");
    check_trace(m, t);
    EXPECT_NE(definition(m).find("N"), std::string::npos);
    EXPECT_TRUE(run(m, "").verdict == Verdict::REJECTED);

    // staying next to blanks, on both ends of the tape
    m.edges[0].rules = parse_rules(m, "a -> #, N");
    m.edges[1].rules = parse_rules(m, "# -> #, L");
    const Trace blank = run(m, "a");
    EXPECT_TRUE(blank.verdict == Verdict::ACCEPTED);
    ASSERT_EQ(blank.steps.size(), 3u);
    EXPECT_EQ(blank.steps[1].head, 0);
    EXPECT_EQ(blank.steps[2].head, -1);
}

TEST(Grammar, DerivationsAndParsers)
{
    const GrammarRun g = run_grammar("S -> aSb | ε", false, "aabb");
    EXPECT_TRUE(g.accepted);
    auto form = [](const Derivation & d, std::size_t i)
    {
        std::vector< std::string > v;
        for (int n : d.steps[i].form) v.push_back(d.tree[n].label);
        return word_text(v);
    };
    EXPECT_EQ(g.leftmost.steps.size(), std::size_t(4));
    EXPECT_EQ(form(g.leftmost, 0), "S");
    EXPECT_EQ(form(g.leftmost, 1), "aSb");
    EXPECT_EQ(form(g.leftmost, 2), "aaSbb");
    EXPECT_EQ(form(g.leftmost, 3), "aabb");
    EXPECT_EQ(g.leftmost.steps[3].rule, "S → ε");
    EXPECT_EQ(g.cyk.size(), std::size_t(4));
    EXPECT_EQ(g.cyk[3][0], "{S}");

    EXPECT_TRUE(!run_grammar("S -> aSb | ε", false, "aab").accepted);
    EXPECT_TRUE(!run_grammar("S -> aSb | ε", false, "abc").accepted);
    EXPECT_ANY_THROW(run_grammar("no arrow", false, ""));

    // leftmost and rightmost derivations differ but end in the same word
    const TextExample e = grammar_examples()[2];
    const GrammarRun x = run_grammar(e.text, true, e.input);
    EXPECT_TRUE(x.slr_error.empty());
    EXPECT_EQ(x.slr_steps.back().action, "accept");
    EXPECT_EQ(x.leftmost.steps.size(), x.rightmost.steps.size());
    for (const Derivation * d : {&x.leftmost, &x.rightmost})
        EXPECT_EQ(form(*d, d->steps.size() - 1), "id * ( id + id )");
    EXPECT_TRUE(form(x.leftmost, 3) != form(x.rightmost, 3));
    EXPECT_TRUE(!run_grammar("S -> SS | a", false, "aaa").slr_error.empty());

    // the PDA of a grammar accepts the same words
    for (const char * text : {"S -> aSb | ε", "S -> aSa | bSb | a | b | ε", "S -> AB; A -> aA | a; B -> b"})
    {
        const Machine m = grammar_to_pda(text, false).machine;
        for (const std::string & w : words("ab", 5))
        {
            EXPECT_EQ(accepts(m, w), run_grammar(text, false, w).accepted);
            check_trace(m, run(m, w));
        }
    }
}

// The grammar of a PDA generates exactly the words that the PDA accepts.
TEST(Convert, PdaToGrammar)
{
    for (const auto & ex : machine_examples(Kind::PDA))
    {
        const GrammarText g = pda_to_grammar(ex.machine);
        EXPECT_TRUE(run_grammar(g.text, true, ex.input).accepted) << ex.title;
        EXPECT_NE(g.report.find("Triple construction"), std::string::npos);
        if (ex.title.find("letters") != std::string::npos) continue;            // 26 symbols: see below
        const std::string symbols = join(input_alphabet(ex.machine), "");
        for (const std::string & w : words(symbols, 6))
            EXPECT_EQ(run_grammar(g.text, true, w).accepted, accepts(ex.machine, w)) << ex.title << ": " << w;
    }
    const std::string letters = pda_to_grammar(machine_examples(Kind::PDA).back().machine).text;
    for (const std::string w : {"", "x", "noon", "racecar"}) EXPECT_TRUE(run_grammar(letters, true, w).accepted) << w;
    for (const std::string w : {"ab", "racecars"}) EXPECT_FALSE(run_grammar(letters, true, w).accepted) << w;

    // one rule per line, the ones of the start variable first
    EXPECT_EQ(pda_to_grammar(machine_examples(Kind::PDA)[0].machine).text,
              "S -> [q0,Z,*]\n[q0,Z,*] -> 0 [q0,X,q1] [q1,Z,*]\n[q0,X,q1] -> 0 [q0,X,q1] [q1,X,q1]\n[q0,X,q1] -> 1\n"
              "[q1,Z,*] -> [q2,Z,*]\n[q1,X,q1] -> 1\n[q2,Z,*] -> ~");

    // a grammar that becomes a PDA and a grammar again
    for (const char * text : {"S -> aSb | ~", "S -> SS | aSb | ~", "S -> aSa | bSb | a | b"})
    {
        const std::string back = pda_to_grammar(grammar_to_pda(text, false).machine).text;
        for (const std::string & w : words("ab", 5))
            EXPECT_EQ(run_grammar(back, true, w).accepted, run_grammar(text, false, w).accepted) << text << ": " << w;
    }
}

TEST(Convert, RandomPdasToGrammars)
{
    std::mt19937 rng(5);
    int accepted = 0, rejected = 0;
    for (int round = 0; round < 120; ++round)
    {
        Machine m;
        m.kind = Kind::PDA;
        m.empty_stack = round % 2;
        m.alphabet = {"a", "b"};
        const int n = 1 + int(rng() % 3);
        for (int i = 0; i < n; ++i) m.add_state(0, 0, rng() % 2 == 0);
        const std::vector< std::string > read{"a", "b", "a", "b", ""}, stack{"Z", "X", ""};
        for (int k = 3 + int(rng() % 6); k > 0; --k)
        {
            const int p = m.states[rng() % n].id, q = m.states[rng() % n].id;
            Rule r;
            r.read = read[rng() % 5];
            r.pop = stack[rng() % 3];
            for (int i = int(rng() % 3); i > 0; --i) r.push.push_back(stack[rng() % 2]);
            if (!m.edge(p, q)) m.edges.push_back({p, q, {}});
            m.edge(p, q)->rules.push_back(r);
        }
        const std::string text = pda_to_grammar(m).text;
        const auto G = CFG< std::string >::from_string(library_grammar(text, true));
        for (const std::string & w : words("ab", 3))
        {
            const bool yes = accepts(m, w);
            ++(yes ? accepted : rejected);
            ASSERT_EQ(G.accepts(code_points(w)), yes) << "round " << round << ", word " << w << "\n" << text;
        }
    }
    EXPECT_GT(accepted, 150);
    EXPECT_GT(rejected, 300);
}

TEST(Convert, NamesInTheGrammarOfAPda)
{
    // S is an input symbol, and the names of the states cannot be used as they are
    Machine m;
    m.kind = Kind::PDA;
    const int p = m.add_state(0, 0, false, "read S"), q = m.add_state(150, 0, true, "read|S"),
              r = m.add_state(300, 0, true, "x->y;");
    m.start = p;
    m.edges.push_back({p, p, parse_rules(m, "S, ~ -> X")});
    m.edges.push_back({p, q, parse_rules(m, "~, X -> ~")});
    m.edges.push_back({q, r, parse_rules(m, "\\s, X -> ~")});
    m.edges.push_back({r, r, parse_rules(m, "\\,, X -> ~")});
    const GrammarText g = pda_to_grammar(m);
    EXPECT_EQ(g.text.compare(0, 6, "S' -> "), 0) << g.text;
    EXPECT_NE(g.report.find("S' generates"), std::string::npos) << g.report;
    for (const std::string & w : words("S ,", 5))
        EXPECT_EQ(run_grammar(g.text, true, w).accepted, accepts(m, w)) << w << "\n" << g.text;
    EXPECT_TRUE(run_grammar(g.text, true, "SSS ,").accepted);

    // symbols that mean something else in a grammar
    for (const std::string bad : {"|", "\\~"})
    {
        m.edges[0].rules = parse_rules(m, bad + ", ~ -> X");
        EXPECT_ANY_THROW(pda_to_grammar(m)) << bad;
    }
    // but only if they are read
    m.edges[0].rules = parse_rules(m, "a, ~ -> |");
    m.edges[1].rules = parse_rules(m, "b, | -> ~");
    m.edges[2].rules = parse_rules(m, "b, | -> ~");
    EXPECT_TRUE(run_grammar(pda_to_grammar(m).text, true, "aabb").accepted);
    EXPECT_FALSE(run_grammar(pda_to_grammar(m).text, true, "abb").accepted);

    // nothing is accepted
    m.state(q)->accepting = m.state(r)->accepting = false;
    const GrammarText none = pda_to_grammar(m);
    EXPECT_EQ(none.text, "S -> S");
    EXPECT_FALSE(run_grammar(none.text, true, "").accepted);
    EXPECT_NE(none.report.find("does not accept any word"), std::string::npos);
}

TEST(Convert, LargePdasToGrammars)
{
    // Every state pushes two symbols and can go anywhere: too many rules.
    for (const int n : {12, 50})
    {
        Machine m;
        m.kind = Kind::PDA;
        for (int i = 0; i < n; ++i) m.add_state(0, 0, true);
        m.start = m.states[0].id;
        for (const State & a : m.states)
            for (const State & b : m.states)
                m.edges.push_back({a.id, b.id, parse_rules(m, "a, X -> XX; b, X -> ~; a, Z -> XZ")});
        try
        {
            pda_to_grammar(m);
            ADD_FAILURE() << n << " states";
        }
        catch (const std::runtime_error & e)
        {
            EXPECT_NE(std::string(e.what()).find("more than 3000 rules"), std::string::npos) << e.what();
        }
    }

    // Many states are fine if there are few ways through them: 50 a's, then 50 b's.
    Machine chain;
    chain.kind = Kind::PDA;
    for (int i = 0; i <= 100; ++i) chain.add_state(0, 0, i == 100);
    chain.start = chain.states[0].id;
    for (int i = 0; i < 100; ++i)
        chain.edges.push_back({chain.states[i].id, chain.states[i + 1].id, parse_rules(chain, i < 50 ? "a, ~ -> X" : "b, X -> ~")});
    const std::string text = pda_to_grammar(chain).text;
    EXPECT_LT(std::count(text.begin(), text.end(), '\n'), 200);
    const std::string half(50, 'a'), word = half + std::string(50, 'b');
    EXPECT_TRUE(run_grammar(text, true, word).accepted);
    EXPECT_FALSE(run_grammar(text, true, word + "b").accepted);
    EXPECT_FALSE(run_grammar(text, true, word.substr(1)).accepted);
}

TEST(Regex, DerivativesAndTree)
{
    const RegexRun r = run_regex("(a|b)*abb", "aabb");
    EXPECT_TRUE(r.accepted);
    EXPECT_EQ(r.steps.size(), std::size_t(5));
    EXPECT_TRUE(r.steps.back().nullable);
    EXPECT_TRUE(!run_regex("(a|b)*abb", "abab").accepted);
    EXPECT_EQ(run_regex("ab", "bb").steps.size(), std::size_t(2));   // stops at ∅
    EXPECT_TRUE(run_regex("é*ε", "éé").accepted);
    EXPECT_ANY_THROW(run_regex("(a", "a"));
    for (const std::string text : {"(a|b)*abb", "a*b*", "(ab)*|b", "a?b+"})
    {
        const std::regex re(text);
        for (const std::string & w : words("ab", 6))
            EXPECT_EQ(run_regex(text, w).accepted, std::regex_match(w, re));
    }
    const Tree t = regex_tree("(a|b)*c");
    EXPECT_EQ(t[0].label, "·");
    EXPECT_EQ(t.size(), std::size_t(6));
}

// The compiler of Visual Studio cannot have raw strings inside the EXPECT macros.
static const std::string PHONE = R"(^\(?\d{3}\)?[-.\s]?\d{3}[-.\s]?\d{4}$)";

TEST(Shorthand, PhoneNumbers)
{
    const Machine n = regex_to_nfa(PHONE, true).machine, d = regex_to_dfa(PHONE, true).machine;
    for (const auto & m : {n, d}) EXPECT_TRUE(validate(m).empty());
    for (const std::string w : {"5551234567", "555-123-4567", "555.123.4567", "555 123 4567", "(555)123-4567", "(555) 123-4567"})
    {
        EXPECT_TRUE(run_regex(PHONE, w, true).accepted) << w;
        EXPECT_TRUE(accepts(n, w)) << w;
        EXPECT_TRUE(accepts(d, w)) << w;
    }
    for (const std::string w : {"", "555-123-456", "555--123-4567", " 5551234567", "5551234567 ", "555 123  4567", "d{3}"})
    {
        EXPECT_FALSE(run_regex(PHONE, w, true).accepted) << w;
        EXPECT_FALSE(accepts(d, w)) << w;
    }
    EXPECT_FALSE(run_regex(PHONE, "5551234567").accepted);          // ordinary symbols without shorthand

    // the steps are in shorthand too
    const RegexRun r = run_regex(PHONE, "(555) 123-4567", true);
    ASSERT_EQ(r.steps.size(), 15u);
    EXPECT_EQ(r.input[5], SPACE);
    const std::string all = R"(\(?\d{3}\)?[-.\s]?\d{3}[-.\s]?\d{4})", after = R"(\d{3}[-.\s]?\d{4})";
    EXPECT_EQ(r.steps[0].rest, all);
    EXPECT_EQ(r.steps[6].rest, after);
    EXPECT_EQ(r.steps[14].rest, EPSILON);

    // and a class is one node of the tree
    const Tree tree = regex_tree(PHONE, true);
    int digits = 0, separators = 0;
    for (const TreeNode & t : tree)
    {
        digits += t.label == "\\d";
        separators += t.label == "[-.\\s]";
    }
    EXPECT_EQ(digits, 10);
    EXPECT_EQ(separators, 2);
}

// What the expression means, how it is printed and what it is converted to,
// compared with the regular expressions of C++.
TEST(Shorthand, AgreesWithTheStandardLibrary)
{
    const std::vector< std::string > patterns{
        "", "a", "a|b", "ab*|(ab)+", "a{2}", "a{2,}b?", "a{1,3}", "(ab){2,3}", "(a|b){2}", "((a+)?b)*", "(a{3})?b", "[ab]c?", "[^a]",
        "[^ab]*", "[a-c]+", "[-a.]*", R"([\]\\^\-]+)", ".", "a.b", R"(\.a)", R"(\d+)", R"(\d+(\.\d\d)?)", R"(\w+\s\w+)", R"(\D\S)",
        R"([\w.]+)", R"([^\d\s]*)", R"(\W+)", "^a$", "^a|b$", "a b", "~", "<a>", "a?b?0?", "(a*)*b", "(|a)b", R"(\bab\b)",
        R"(a\b.b)", "(?=.*a)(?=.*b).*", "(?!a)[ab]+", "a(?!b).?"};
    std::vector< std::string > inputs = words("ab", 4);
    std::mt19937 rng(17);
    const std::string letters = "aabbc0 0.-_~\\]^<>Z";
    for (int i = 0; i < 250; ++i)
    {
        std::string w;
        for (int k = 1 + int(rng() % 5); k > 0; --k) w += letters[rng() % letters.size()];
        inputs.push_back(w);
    }
    for (const std::string & text : patterns)
    {
        const std::regex re(text);
        const std::string shown = run_regex(text, "", true).steps[0].rest;
        const bool printed = !regex_tree(text, true).empty() && shown != EPSILON;
        const Machine n = regex_to_nfa(text, true).machine, d = regex_to_dfa(text, true).machine;
        const std::vector< std::string > Sigma = input_alphabet(d);
        const bool has_space = std::find(Sigma.begin(), Sigma.end(), SPACE) != Sigma.end();
        for (std::size_t i = 0; i < inputs.size(); ++i)
        {
            const std::string & w = inputs[i];
            const bool in = std::regex_match(w, re);
            // without a tree, every run computes the DFA again
            if (printed || i % 25 == 0)
            {
                ASSERT_EQ(run_regex(text, w, true).accepted, in) << text << " on " << w;
            }
            if (printed)
            {
                ASSERT_EQ(run_regex(shown, w, true).accepted, in) << text << " as " << shown << " on " << w;
            }
            // on its own, ~ can be the empty string there; a space may only separate symbols
            if (w == "~" || (w.find(' ') != std::string::npos && !has_space)) continue;
            ASSERT_EQ(accepts(n, w), in) << text << " on " << w;
            ASSERT_EQ(accepts(d, w), in) << text << " on " << w;
        }
    }
}

TEST(Shorthand, WhatCannotBeDoneIsExplained)
{
    auto message = [](const std::string & text, const std::string & input) -> std::string
    {
        try { run_regex(text, input, true); }
        catch (const std::exception & e) { return e.what(); }
        return "";
    };
    auto note = [](const std::string & text, bool shorthand)
    {
        std::string s;
        regex_tree(text, shorthand, &s);
        return s;
    };
    const std::string back = R"((a|b)\1)", tab = R"(a\tb)", look = "(?=.*a).*b";
    EXPECT_NE(message("(a", "a").find("missing ')'"), std::string::npos);
    EXPECT_NE(message(back, "aa").find("not regular"), std::string::npos);
    EXPECT_NE(message("é+", "é").find("ASCII"), std::string::npos);
    EXPECT_NE(message("a", "é").find("ASCII"), std::string::npos);
    EXPECT_NE(message("a{9999}{9}", "a"), "");
    EXPECT_NE(message(".{5000}", "a").find("too many"), std::string::npos);
    EXPECT_ANY_THROW(regex_to_nfa(back, true));
    EXPECT_ANY_THROW(regex_to_dfa("a{2500}", true));
    EXPECT_EQ(message("(a|b)*", "ab"), "");

    EXPECT_EQ(note(PHONE, true), "");
    EXPECT_EQ(note("(a|b)*abb", false), "");
    EXPECT_NE(note(tab, true).find("No input matches"), std::string::npos);
    EXPECT_NE(note(look, true).find("no syntax tree"), std::string::npos);
    EXPECT_NE(note("a{500}", true).find("too many nodes"), std::string::npos);
    EXPECT_NE(note(std::string(500, 'a'), false).find("too many nodes"), std::string::npos);

    // the steps of a lookahead are the states of the DFA that can be opened
    const Machine d = regex_to_dfa(look, true).machine;
    const RegexRun r = run_regex(look, "xab", true);
    const Trace t = run(d, "xab");
    EXPECT_TRUE(r.accepted);
    ASSERT_EQ(r.steps.size(), 4u);
    for (std::size_t i = 0; i < 4; ++i)
        EXPECT_NE(r.steps[i].rest.find(d.state(t.steps[i].active.at(0))->name), std::string::npos) << i;
    const std::string word = R"(\bcat\b)";
    EXPECT_EQ(run_regex(word, "cow", true).steps.size(), 3u);           // stops at ∅
    EXPECT_EQ(run_regex(word, "cow", true).steps.back().rest, EMPTY_SET);
}

TEST(Shorthand, IsRecognized)
{
    const std::string escaped = R"(\[a\]\{3\}\$)", digit = R"(\d+)", lookahead = "(?=a)b";
    for (const std::string & text : {PHONE, digit, std::string("[a-z]+"), std::string("a{3}"), std::string("a{2,}"),
                                     std::string("^ab"), std::string("ab$"), lookahead})
        EXPECT_TRUE(looks_like_shorthand(text)) << text;
    for (const std::string & text : {escaped, std::string("(a|b)*abb"), std::string("{}"), std::string("a|{}"), std::string("~"),
                                     std::string("{a}"), std::string("")})
        EXPECT_FALSE(looks_like_shorthand(text)) << text;
    for (const TextExample & ex : regex_examples()) EXPECT_EQ(looks_like_shorthand(ex.text), ex.shorthand) << ex.title;
}

TEST(Shorthand, SpacesCanBeSymbols)
{
    EXPECT_EQ(parse_word("a b", {"a", "b"}), (std::vector< std::string >{"a", "b"}));
    EXPECT_EQ(parse_word(" a b", {"a", "b", SPACE}), (std::vector< std::string >{SPACE, "a", SPACE, "b"}));
    EXPECT_EQ(parse_word("", {"a", SPACE}), std::vector< std::string >{});

    // also in the other notation, with a backslash
    const std::string text = R"(a\ b)";
    EXPECT_TRUE(run_regex(text, "a b").accepted);
    EXPECT_FALSE(run_regex(text, "ab").accepted);
    EXPECT_TRUE(accepts(regex_to_dfa(text).machine, "a b"));
    EXPECT_TRUE(run_regex(fa_to_regex(regex_to_dfa(text).machine), "a b").accepted);
}

TEST(Labels, RangesAndEscapes)
{
    Machine m;
    m.kind = Kind::NFA;
    auto symbols = [&](const std::string & text)
    {
        std::vector< std::string > v;
        for (const Rule & r : parse_rules(m, text)) v.push_back(r.read);
        return v;
    };
    typedef std::vector< std::string > Symbols;
    EXPECT_EQ(symbols("0..9"), (Symbols{"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"}));
    EXPECT_EQ(symbols("0…3, x"), (Symbols{"0", "1", "2", "3", "x"}));
    EXPECT_EQ(symbols("a..c b"), (Symbols{"a", "b", "c"}));
    EXPECT_EQ(symbols("9..0"), (Symbols{"9..0"}));              // not a range
    EXPECT_EQ(symbols("a..Z"), (Symbols{"a..Z"}));
    EXPECT_EQ(symbols("Z..a"), (Symbols{"Z..a"}));
    EXPECT_EQ(symbols("a,b"), (Symbols{"a", "b"}));
    const std::string special = R"(\,, \~, \\, \s, ~)";
    EXPECT_EQ(symbols(special), (Symbols{",", "~", "\\", SPACE, ""}));
    EXPECT_EQ(symbols("\\"), Symbols{"\\"});

    const auto digits = label_parts(m.kind, parse_rules(m, "x, 0..9, ~, a..d"));
    ASSERT_EQ(digits.size(), 7u);                               // a, b, c, d is short enough
    EXPECT_EQ(digits[1].text, "0…9");
    EXPECT_EQ(digits[1].first, 1);
    EXPECT_EQ(digits[1].last, 10);
    EXPECT_EQ(digits[2].text, EPSILON);

    // editing a label without a change keeps every symbol
    std::vector< Rule > all;
    for (int c = 32; c < 127; ++c)
    {
        Rule r;
        r.read = c == 32 ? SPACE : std::string(1, char(c));
        all.push_back(r);
    }
    all.push_back(Rule());                                      // ε
    const std::string text = rules_text(Kind::NFA, all);
    EXPECT_EQ(parse_rules(m, text), all) << text;
    EXPECT_NE(text.find("A..Z"), std::string::npos);

    m.kind = Kind::DFA;
    m.add_state(0, 0, true);
    m.edges.push_back({0, 0, parse_rules(m, "0..9")});
    EXPECT_NE(latex_picture(m, {}).find("$0, \\dots, 9$"), std::string::npos) << latex_picture(m, {});
}

TEST(Labels, RangesInAPda)
{
    Machine m;
    m.kind = Kind::PDA;
    auto shown = [&](const std::string & text)
    {
        std::vector< std::string > v;
        for (const LabelPart & p : label_parts(m.kind, parse_rules(m, text))) v.push_back(p.text);
        return join(v, "; ");
    };
    // one move for each symbol
    auto rules = parse_rules(m, "0..9, X -> Y X");
    ASSERT_EQ(rules.size(), 10u);
    EXPECT_EQ(rule_text(m.kind, rules[3]), "3, X → YX");
    EXPECT_EQ(shown("0..9, X -> Y X"), "0…9, X → YX");
    EXPECT_EQ(shown("~, a..f -> ~"), "ε, a…f → ε");
    // the same letter in every place
    rules = parse_rules(m, "a..z, a..z -> ~; a..z, ~ -> a..z");
    ASSERT_EQ(rules.size(), 52u);
    EXPECT_EQ(rule_text(m.kind, rules[1]), "b, b → ε");
    EXPECT_EQ(rule_text(m.kind, rules[27]), "b, ε → b");
    EXPECT_EQ(shown("a..z, a..z -> ~; a..z, ~ -> a..z"), "a…z, a…z → ε; a…z, ε → a…z");
    for (const std::string push : {"a..z X", "a..zX", "a…z X"})
        EXPECT_EQ(shown("a..z, X -> " + push), "a…z, X → a…z X") << push;
    EXPECT_EQ(parse_rules(m, "a..z, X -> a..zX").at(2).push, (std::vector< std::string >{"c", "X"}));
    // short ranges stay separate moves
    EXPECT_EQ(shown("a..c, X -> ~"), "a, X → ε; b, X → ε; c, X → ε");
    for (const std::string bad : {"a..z, 0..9 -> ~", "a..z, X -> 0..9", "a, b, c -> ~", "a b, X -> ~", ", X -> ~"})
        EXPECT_ANY_THROW(parse_rules(m, bad)) << bad;

    // a comma, a space and ~ can be symbols too
    const std::string special = R"(\,, \s -> \~ \,)";
    rules = parse_rules(m, special);
    ASSERT_EQ(rules.size(), 1u);
    EXPECT_EQ(rules[0].read, ",");
    EXPECT_EQ(rules[0].pop, SPACE);
    EXPECT_EQ(rules[0].push, (std::vector< std::string >{"~", ","}));
    // a space only separates symbols, it is not pushed
    EXPECT_EQ(parse_rules(m, "a, X -> Y X"), parse_rules(m, "a, X -> YX"));
    EXPECT_EQ(parse_rules(m, "a, X -> Y Z0").at(0).push, (std::vector< std::string >{"Y", "Z0"}));
    // "Y, X" and "Y,X" are both Y on top of X
    EXPECT_EQ(shown("a, X -> Y, X"), "a, X → YX");
    EXPECT_EQ(shown("a, X -> Y,X"), "a, X → YX");
}

TEST(Labels, RangesAndListsInATuringMachine)
{
    Machine m;
    m.kind = Kind::TM;
    auto shown = [&](const std::string & text)
    {
        std::vector< std::string > v;
        for (const LabelPart & p : label_parts(m.kind, parse_rules(m, text))) v.push_back(p.text);
        return join(v, "; ");
    };
    EXPECT_EQ(shown("0, 1 -> R"), "0, 1 → R");
    EXPECT_EQ(shown("0 -> 0, R; 1 -> 1, R"), "0, 1 → R");
    EXPECT_EQ(shown("0 -> R"), "0 → 0, R");
    EXPECT_EQ(shown("0, 1 -> X, R"), "0, 1 → X, R");
    EXPECT_EQ(shown("0, 1 -> 1, L"), "0, 1 → 1, L");
    EXPECT_EQ(shown("0, 1 -> 1, 0, L"), "0 → 1, L; 1 → 0, L");              // one for each
    EXPECT_EQ(shown("0 -> R; 1 -> L"), "0 → 0, R; 1 → 1, L");
    EXPECT_EQ(shown("0..9 -> R"), "0…9 → R");
    EXPECT_EQ(shown("0..9, a, _ -> X, N"), "0…9, a, _ → X, N");
    EXPECT_EQ(shown("a..z -> A..Z, R"), "a…z → A…Z, R");
    EXPECT_EQ(shown("a..z -> a..z, R"), "a…z → R");
    const auto rules = parse_rules(m, "a..z -> A..Z, R");
    ASSERT_EQ(rules.size(), 26u);
    EXPECT_EQ(rule_text(m.kind, rules[25]), "z → Z, R");
    // long lists take several lines
    std::vector< std::string > lines;
    const std::string many = "a, c, e, g, i, k, m, o, q, s, u, w, y, 1, 3, 5, 7, 9 -> R";
    for (const LabelPart & p : label_parts(m.kind, parse_rules(m, many)))
    {
        EXPECT_LE(code_points(p.text).size(), 28u);
        lines.push_back(p.text);
    }
    EXPECT_EQ(lines.size(), 3u);
    for (const std::string bad : {"0 -> 1, 0, R", "a..z -> 0..9, R", "0, 1 -> X", "-> R", "0 -> , R", "0, 1 -> 2, 3, 4, R"})
        EXPECT_ANY_THROW(parse_rules(m, bad)) << bad;

    // a range is as many moves for a deterministic machine
    m.add_state(0, 0);
    m.edges.push_back({0, 0, parse_rules(m, "0..9 -> R; 5 -> X, R")});
    EXPECT_ANY_THROW(run(m, "5"));
}

// Whatever moves are on an arrow, opening and saving the label keeps them.
TEST(Labels, EditingWithoutAChangeKeepsEveryMove)
{
    std::mt19937 rng(23);
    const std::vector< std::string > symbols{"a", "b", "c", "d", "e", "f", "g", "0", "1", "2", "3", "4", "5", "X", "Y", "Z0", ",", "~",
                                             "\\", ".", "/", "(", "*", "é", SPACE, "e", "p", "s", "R", "L"};
    auto symbol = [&] { return symbols[rng() % symbols.size()]; };
    int grouped = 0;
    for (int round = 0; round < 3000; ++round)
    {
        Machine m;
        m.kind = std::vector< Kind >{Kind::NFA, Kind::PDA, Kind::TM}[round % 3];
        std::vector< Rule > rules;
        for (int k = 1 + int(rng() % 3); k > 0; --k)
        {
            Rule r;
            r.read = symbol();
            if (m.kind != Kind::TM && rng() % 6 == 0) r.read = "";
            if (m.kind == Kind::PDA)
            {
                if (rng() % 4 > 0) r.pop = symbol();
                for (int i = int(rng() % 4); i > 0; --i) r.push.push_back(symbol());
            }
            if (m.kind == Kind::TM)
            {
                r.write = rng() % 3 ? r.read : symbol();
                r.move = "LRN"[rng() % 3];
            }
            const bool ranges = rng() % 2 == 0;
            for (int i = 0; i < (ranges ? 6 : 1); ++i)          // a to f in some of the places
            {
                Rule x = r;
                const std::string letter(1, char('a' + i));
                if (ranges) x.read = letter;
                if (ranges && !x.pop.empty() && r.pop[0] % 2) x.pop = letter;
                if (ranges && !x.push.empty() && r.push[0][0] % 2) x.push[0] = letter;
                if (ranges && m.kind == Kind::TM && r.write == r.read) x.write = letter;
                if (std::find(rules.begin(), rules.end(), x) == rules.end()) rules.push_back(x);
            }
        }
        m.add_state(0, 0);
        m.edges.push_back({0, 0, rules});
        const std::string text = rules_text(m.kind, rules);
        ASSERT_EQ(parse_rules(m, text), rules) << text;
        const auto parts = label_parts(m.kind, rules);
        grouped += parts.size() < rules.size();
        int next = 0;                                           // the parts cover all rules in order
        for (const LabelPart & p : parts)
        {
            ASSERT_EQ(p.first, next) << text;
            next = p.last + 1;
        }
        ASSERT_EQ(next, int(rules.size()));
    }
    EXPECT_GT(grouped, 1000);
}

TEST(Labels, Alphabets)
{
    typedef std::vector< std::string > Symbols;
    EXPECT_EQ(parse_alphabet(Kind::DFA, "a, b"), (Symbols{"a", "b"}));
    EXPECT_EQ(parse_alphabet(Kind::DFA, "ab"), (Symbols{"a", "b"}));
    EXPECT_EQ(parse_alphabet(Kind::DFA, "if then"), (Symbols{"if", "then"}));
    EXPECT_EQ(parse_alphabet(Kind::DFA, "0..3, x"), (Symbols{"0", "1", "2", "3", "x"}));
    EXPECT_EQ(parse_alphabet(Kind::DFA, "0..3").size(), 4u);
    EXPECT_EQ(parse_alphabet(Kind::DFA, "a ~"), Symbols{"a"});
    EXPECT_EQ(parse_alphabet(Kind::TM, "a ~"), (Symbols{"a", "~"}));
    EXPECT_EQ(parse_alphabet(Kind::DFA, ""), Symbols{});
    const Symbols many{"~", ",", "\\", SPACE, "a", "b", "c", "d", "e", "0"};
    EXPECT_EQ(parse_alphabet(Kind::DFA, alphabet_text(many)), many) << alphabet_text(many);
}

TEST(Labels, ExamplesWithRanges)
{
    const Machine name = machine_examples(Kind::DFA).back().machine;
    for (const std::string w : {"x", "_", "max_value", "A1"}) EXPECT_TRUE(accepts(name, w)) << w;
    for (const std::string w : {"", "1a", "7"}) EXPECT_FALSE(accepts(name, w)) << w;
    const Machine pal = machine_examples(Kind::PDA).back().machine;
    for (const std::string w : {"", "a", "racecar", "noon", "zz"}) EXPECT_TRUE(accepts(pal, w)) << w;
    for (const std::string w : {"ab", "racecars", "abab"}) EXPECT_FALSE(accepts(pal, w)) << w;
    const Machine capitals = machine_examples(Kind::TM).back().machine;
    EXPECT_EQ(run(capitals, "my_file2").output, "MY_FILE2");
    EXPECT_EQ(run(capitals, "Bob").output, "BOB");
    // the labels are as short as they were typed
    EXPECT_EQ(rules_text(Kind::PDA, pal.edge(0, 0)->rules), "a..z, ~ → a..z");
    EXPECT_EQ(rules_text(Kind::TM, capitals.edge(0, 0)->rules), "a..z → A..Z, R\nA..Z, 0..9, _ → R");
    EXPECT_NE(latex_picture(pal, {}).find("$a\\dots z, a\\dots z \\to \\epsilon$"), std::string::npos) << latex_picture(pal, {});
    EXPECT_NE(latex_picture(capitals, {}).find("$A, \\dots, Z, 0, \\dots, 9, \\_ \\to R$"), std::string::npos)
        << latex_picture(capitals, {});
}

TEST(Layout, StatesDoNotOverlap)
{
    std::mt19937 rng(3);
    for (int round = 0; round < 50; ++round)
    {
        Machine m = random_machine(rng, Kind::NFA);
        auto_layout(m);
        for (const State & a : m.states)
            for (const State & b : m.states)
                if (a.id < b.id) {
                    EXPECT_TRUE(std::abs(a.y - b.y) >= 100
                          || std::abs(a.x - b.x) >= (state_width(a.name) + state_width(b.name)) / 2 + 40);
                }
    }
}

//-----------------------------------------------------------------------------
// The empty string: typed as ~, shown as ε
//-----------------------------------------------------------------------------
TEST(EmptyString, CanBeTypedInSeveralWays)
{
    Machine m;
    m.kind = Kind::NFA;
    for (const char * text : {"~", "ε", "eps", "epsilon", ""}) EXPECT_EQ(parse_rules(m, text).at(0).read, "") << text;
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "a, ε")), "a, ~");
    EXPECT_EQ(rule_text(m.kind, parse_rules(m, "~")[0]), "ε");
    m.kind = Kind::PDA;
    for (const char * text : {"~, ~ -> ~", "ε, ε → ε", "eps, epsilon / eps"})
    {
        EXPECT_EQ(rules_text(m.kind, parse_rules(m, text)), "~, ~ → ~") << text;
        EXPECT_EQ(rule_text(m.kind, parse_rules(m, text)[0]), "ε, ε → ε") << text;
    }

    for (const char * text : {"", "  ", "~", "ε"}) EXPECT_TRUE(parse_word(text, {"a"}).empty()) << text;
    EXPECT_EQ(parse_word("~", {"~"}).size(), 1u);           // a Turing machine may use it as a symbol
    EXPECT_EQ(parse_word("a~", {"a"}).size(), 2u);
}

TEST(EmptyString, InGrammarsAndRegexes)
{
    for (const char * text : {"S -> aSb | ~", "S -> aSb | ε", "S -> aSb |"})
    {
        const GrammarRun g = run_grammar(text, false, "aabb");
        EXPECT_TRUE(g.accepted) << text;
        EXPECT_EQ(g.leftmost.steps.back().rule, "S → ε");
        EXPECT_EQ(g.slr_steps.at(2).action, "reduce S -> ε");
        EXPECT_TRUE(run_grammar(text, false, "~").accepted);
        EXPECT_TRUE(run_grammar(text, false, "").accepted);
    }
    EXPECT_TRUE(run_grammar("S -> a S b | ~", true, "a a b b").accepted);
    EXPECT_TRUE(run_grammar("S -> a S b|~;", true, "a a b b").accepted);
    EXPECT_TRUE(run_grammar("S ->~", true, "").accepted);
    EXPECT_TRUE(run_grammar("S -> x~y", true, "x~y").accepted);         // part of a name

    for (const char * text : {"(a|~)b", "(a|ε)b", "(a|())b"})
    {
        EXPECT_TRUE(run_regex(text, "b").accepted) << text;
        EXPECT_TRUE(run_regex(text, "ab").accepted) << text;
        EXPECT_FALSE(run_regex(text, "a").accepted) << text;
        EXPECT_EQ(run_regex(text, "b").steps[0].rest, "(ε|a)b") << text;
    }
    EXPECT_FALSE(run_regex("\\~", "").accepted);                         // the character itself
    EXPECT_TRUE(run_regex("\\~", "~").accepted);
    EXPECT_TRUE(run_regex("<a~b>", "a~b").accepted);

    // what is shown can be typed back in
    for (const char * text : {"~|a|\\~", "(\\~|<a~b>|b)*", "\\\\|~", "{}", "\\{\\}a|{a}"})
    {
        const std::string shown = run_regex(text, "").steps[0].rest;
        EXPECT_EQ(run_regex(shown, "").steps[0].rest, shown);
        for (const char * w : {"", "~", "a", "a~b", "\\"})
            EXPECT_EQ(run_regex(text, w).accepted, run_regex(shown, w).accepted) << text << " on " << w;
    }
    try { run_regex("(a|~", ""); FAIL(); }
    catch (const std::exception & e) { EXPECT_TRUE(std::string(e.what()).find("(a|ε") != std::string::npos) << e.what(); }
}

// The app shows ε, but in text that can be edited it writes ~.
TEST(EmptyString, IsShownAsEpsilonButEditedAsTilde)
{
    std::string all, edited;
    for (Kind kind : {Kind::DFA, Kind::NFA, Kind::PDA, Kind::TM})
        for (const MachineExample & ex : machine_examples(kind))
        {
            all += ex.title + definition(ex.machine);
            for (const Edge & e : ex.machine.edges)
            {
                edited += rules_text(kind, e.rules);
                for (const Rule & r : e.rules) all += rule_text(kind, r);
            }
            for (View view : {View::NORMAL, View::SINGLE_MOVES, View::ALL_BRANCHES})
                for (const std::string & input : {ex.input, std::string()})
                {
                    const Trace t = run(ex.machine, input, view);
                    all += t.summary + t.output;
                    for (const Step & s : t.steps) all += s.state + s.move;
                }
        }
    for (const TextExample & ex : grammar_examples())
    {
        const GrammarRun g = run_grammar(ex.text, ex.spaced, ex.input);
        edited += ex.text;
        all += g.summary + g.slr_table + g.slr_error + grammar_to_pda(ex.text, ex.spaced).report;
        for (const ShiftReduceStep & s : g.slr_steps) all += s.stack + s.input + s.action;
        for (const DerivationStep & s : g.leftmost.steps) all += s.rule;
    }
    for (const MachineExample & ex : machine_examples(Kind::NFA)) edited += fa_to_regex(ex.machine);
    for (const TreeNode & n : regex_tree("a|~")) all += n.label;
    EXPECT_EQ(all.find("~"), std::string::npos);
    EXPECT_NE(all.find("ε"), std::string::npos);
    EXPECT_EQ(edited.find("ε"), std::string::npos);
    EXPECT_NE(edited.find("~"), std::string::npos);
    const std::string def = definition(machine_examples(Kind::NFA)[1].machine);
    EXPECT_NE(def.find("a     b     ε\n"), std::string::npos) << def;

    // a state whose name contains "eps" keeps it
    Machine m;
    m.kind = Kind::NFA;
    m.add_state(0, 0, true, "steps");
    m.edges.push_back({m.start, m.start, parse_rules(m, "a, ~")});
    EXPECT_NE(definition(m).find("steps"), std::string::npos);
}

//-----------------------------------------------------------------------------
// Other ways to look at a nondeterministic machine
//-----------------------------------------------------------------------------
// The empty set in a regular expression: typed as {}, shown as ∅
TEST(EmptySet, InRegexes)
{
    for (const char * text : {"{}", "{ }", "∅", "a{}", "{}a|{}"})
        for (const char * word : {"", "a", "{}", "∅"})
            EXPECT_FALSE(run_regex(text, word).accepted) << text << " on " << word;
    EXPECT_EQ(run_regex("{}", "").steps[0].rest, "∅");
    EXPECT_EQ(regex_tree("{}").at(0).label, "∅");
    EXPECT_TRUE(run_regex("{}*", "").accepted);
    EXPECT_FALSE(run_regex("{}*", "a").accepted);
    EXPECT_TRUE(run_regex("a|{}", "a").accepted);
    EXPECT_EQ(regex_to_dfa("{}").machine.states.size(), 1u);

    // the characters themselves
    for (const char * text : {"\\{\\}", "\\{}", "{\\}", "({)(})", "<{><}>"})
    {
        const RegexRun r = run_regex(text, "{}");
        EXPECT_TRUE(r.accepted) << text;
        EXPECT_FALSE(run_regex(text, "").accepted) << text;
        EXPECT_EQ(r.steps[0].rest, "\\{\\}") << text;       // can be typed back in
    }
    EXPECT_TRUE(run_regex("{a}", "{a}").accepted);
    EXPECT_TRUE(run_regex("<{}>", "{}").accepted);              // a single symbol

    // a machine that accepts nothing
    Machine m;
    m.kind = Kind::DFA;
    m.add_state(0, 0);
    m.edges.push_back({0, 0, parse_rules(m, "a")});
    EXPECT_EQ(fa_to_regex(m), "{}");
}

TEST(View, SingleMovesAddUpToTheWholeSteps)
{
    std::mt19937 rng(11);
    for (int round = 0; round < 60; ++round)
    {
        const Machine m = random_machine(rng, Kind::NFA);
        for (const std::string w : {"", "a", "ab", "abba", "bbab"})
        {
            const Trace whole = run(m, w), single = run(m, w, View::SINGLE_MOVES);
            check_trace(m, single);
            EXPECT_TRUE(single.verdict == whole.verdict);
            EXPECT_EQ(single.summary, whole.summary);
            std::size_t k = 0;
            for (std::size_t i = 0; i < whole.steps.size(); ++i)
            {
                // collect single steps until all moves of the whole step are there
                const Step & s = whole.steps[i];
                typedef std::tuple< int, int, int > F;
                std::multiset< F > want, got;
                for (const Fired & f : s.fired) want.insert(F(f.from, f.to, f.rule));
                for (;; ++k)
                {
                    ASSERT_LT(k, single.steps.size());
                    ASSERT_LE(single.steps[k].fired.size(), 1u);
                    for (const Fired & f : single.steps[k].fired) got.insert(F(f.from, f.to, f.rule));
                    if (single.steps[k].waiting.empty() && single.steps[k].consumed == s.consumed
                        && got == want) break;
                }
                std::set< int > a(s.active.begin(), s.active.end()),
                                b(single.steps[k].active.begin(), single.steps[k].active.end());
                EXPECT_EQ(a, b);
                EXPECT_EQ(single.steps[k].state, s.state);
                ++k;
            }
            EXPECT_EQ(k, single.steps.size());
        }
    }
}

TEST(View, SingleMovesTellTheStory)
{
    const Trace t = run(machine_examples(Kind::NFA)[1].machine, "ab", View::SINGLE_MOVES);
    std::vector< std::string > moves, states;
    for (const Step & s : t.steps) { moves.push_back(s.move); states.push_back(s.state); }
    EXPECT_EQ(moves, (std::vector< std::string >{"", "s reads ε → a*", "s reads ε → b*", "s has no move on a",
                                                 "a* reads a → a*", "b* has no move on a", "a* has no move on b"}));
    EXPECT_EQ(states, (std::vector< std::string >{"{s}", "{a*, s}", "{a*, b*, s}", "waiting: {a*, b*}",
                                                  "{a*}, waiting: {b*}", "{a*}", "Null"}));
}

// Can this machine accept w?  A plain search, to compare with.
static bool pda_accepts(const Machine & m, const std::string & w, std::size_t max_stack)
{
    typedef std::tuple< int, std::size_t, std::vector< std::string > > Config;
    std::vector< Config > todo{Config(m.start, 0, {m.bottom})};
    std::set< Config > seen(todo.begin(), todo.end());
    while (!todo.empty())
    {
        const auto [q, pos, stack] = todo.back();
        todo.pop_back();
        if (pos == w.size() && (m.empty_stack ? stack.empty() : m.state(q)->accepting)) return true;
        if (stack.empty()) continue;
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules)
            {
                if (e.from != q || (!r.pop.empty() && r.pop != stack[0])) continue;
                if (!r.read.empty() && (pos == w.size() || r.read != std::string(1, w[pos]))) continue;
                std::vector< std::string > next = r.push;
                next.insert(next.end(), stack.begin() + (r.pop.empty() ? 0 : 1), stack.end());
                if (next.size() > max_stack) continue;
                Config c(e.to, pos + (r.read.empty() ? 0 : 1), next);
                if (seen.insert(c).second) todo.push_back(c);
            }
    }
    return false;
}

static Machine random_pda(std::mt19937 & rng)
{
    Machine m;
    m.kind = Kind::PDA;
    m.alphabet = {"a", "b"};
    m.empty_stack = rng() % 2 == 0;
    const int n = 1 + int(rng() % 3);
    for (int i = 0; i < n; ++i) m.add_state(0, 0, rng() % 2 == 0);
    const std::vector< std::string > reads{"a", "b", ""}, stack{"Z", "X", ""};
    for (int k = 2 + int(rng() % 5); k > 0; --k)
    {
        const int q = int(rng() % n), p = int(rng() % n);
        Rule r;
        r.read = reads[rng() % 3];
        r.pop = stack[rng() % 3];
        for (int i = int(rng() % 3); i > 0; --i) r.push.push_back(stack[rng() % 2]);
        if (!m.edge(q, p)) m.edges.push_back({q, p, {}});
        auto & rules = m.edge(q, p)->rules;
        if (std::find(rules.begin(), rules.end(), r) == rules.end()) rules.push_back(r);
    }
    return m;
}

// The route of every branch, move by move, is a run of the PDA that ends there.
TEST(View, RoutesOfBranches)
{
    int longest = 0;
    for (const auto & ex : machine_examples(Kind::PDA))
    {
        const Trace t = run(ex.machine, ex.input, View::ALL_BRANCHES);
        for (int step = 0; step < int(t.steps.size()); ++step)
            for (int b = 0; b < int(t.steps[step].branches.size()); ++b)
            {
                const std::vector< int > route = branch_route(t, step, b);
                ASSERT_EQ(route.size(), std::size_t(step + 1));
                EXPECT_EQ(route.back(), b);
                EXPECT_EQ(t.steps[0].branches.at(route[0]).state, ex.machine.start);
                longest = std::max(longest, step);
                for (int i = 1; i <= step; ++i)
                {
                    const Branch & from = t.steps[i - 1].branches.at(route[i - 1]), & to = t.steps[i].branches.at(route[i]);
                    EXPECT_TRUE(from.end == Branch::GOES_ON);
                    EXPECT_EQ(to.fired.from, from.state);
                    EXPECT_EQ(to.fired.to, to.state);
                    const Rule & r = ex.machine.edge(to.fired.from, to.fired.to)->rules.at(to.fired.rule);
                    EXPECT_EQ(to.consumed, from.consumed + (r.read.empty() ? 0 : 1));
                    if (!r.read.empty()) { EXPECT_EQ(r.read, t.input.at(from.consumed)); }
                    std::vector< std::string > stack = r.push;
                    if (!r.pop.empty()) { EXPECT_EQ(r.pop, from.stack.at(0)); }
                    stack.insert(stack.end(), from.stack.begin() + (r.pop.empty() ? 0 : 1), from.stack.end());
                    EXPECT_EQ(to.stack, stack);
                }
            }
    }
    EXPECT_GT(longest, 5);
}

TEST(View, AllBranchesOfAPda)
{
    std::mt19937 rng(5);
    int finished = 0;
    for (int round = 0; round < 150; ++round)
    {
        const Machine m = random_pda(rng);
        for (const std::string w : {"", "a", "ab", "ba"})
        {
            const Trace t = run(m, w, View::ALL_BRANCHES);
            EXPECT_TRUE(t.verdict == run(m, w).verdict);
            ASSERT_FALSE(t.steps.empty());
            int accepting = 0;
            for (std::size_t i = 0; i < t.steps.size(); ++i)
            {
                const Step & s = t.steps[i];
                ASSERT_FALSE(s.branches.empty());
                std::set< int > states;
                for (const Branch & b : s.branches)
                {
                    states.insert(b.state);
                    if (b.end != Branch::ACCEPTS) continue;
                    ++accepting;
                    EXPECT_EQ(b.consumed, int(w.size()));
                    EXPECT_TRUE(m.empty_stack ? b.stack.empty() : m.state(b.state)->accepting);
                    EXPECT_EQ(i + 1, t.steps.size());               // stops there
                }
                EXPECT_EQ(states, std::set< int >(s.active.begin(), s.active.end()));
                EXPECT_EQ(s.fired.empty(), i == 0);
            }
            if (t.summary.find("too many") != std::string::npos) continue;
            ++finished;
            EXPECT_EQ(accepting > 0, t.verdict == Verdict::ACCEPTED);
            EXPECT_EQ(accepting > 0, pda_accepts(m, w, 12));
        }
    }
    EXPECT_GT(finished, 300);

    const Machine pal = machine_examples(Kind::PDA)[1].machine;
    Trace t = run(pal, "0110", View::ALL_BRANCHES);
    EXPECT_EQ(t.summary, "A branch accepts after 6 moves.");
    ASSERT_EQ(t.steps[4].branches.size(), 3u);
    EXPECT_EQ(t.steps[4].branches[1].end, Branch::STUCK);
    EXPECT_EQ(join(t.steps[4].branches[1].stack, ""), "110Z");
    EXPECT_EQ(t.steps[4].branches[2].move, "pop: 1, 1 → ε");
    t = run(pal, "011", View::ALL_BRANCHES);
    EXPECT_EQ(t.summary, "Every branch ends without accepting.");
    for (const Branch & b : t.steps.back().branches) EXPECT_EQ(b.end, Branch::REJECTS);

    // branches that never stop and multiply
    Machine wild;
    wild.kind = Kind::PDA;
    const int q = wild.add_state(0, 0);
    wild.edges.push_back({q, q, parse_rules(wild, "~, ~ -> X; ~, ~ -> Y; a, X -> ~")});
    t = run(wild, "a", View::ALL_BRANCHES);
    EXPECT_NE(t.summary.find("too many"), std::string::npos) << t.summary;
    // and one that goes round in circles
    wild.edges = {{q, q, parse_rules(wild, "~, ~ -> ~")}};
    t = run(wild, "", View::ALL_BRANCHES);
    ASSERT_EQ(t.steps.size(), 1u);
    EXPECT_EQ(t.steps[0].branches[0].end, Branch::REPEATS);
}

//-----------------------------------------------------------------------------
// Deterministic PDAs
//-----------------------------------------------------------------------------
TEST(Model, ConflictsOfAPda)
{
    const auto examples = machine_examples(Kind::PDA);
    EXPECT_TRUE(conflicts(examples[0].machine).empty());
    EXPECT_EQ(conflicts(examples[1].machine),
              (std::vector< std::string >{"push: 0, ε → 0  or  ε, ε → ε", "push: 1, ε → 1  or  ε, ε → ε"}));
    EXPECT_EQ(conflicts(examples[2].machine).size(), 1u);

    auto count = [](const std::string & rules)
    {
        Machine m;
        m.kind = Kind::PDA;
        const int q = m.add_state(0, 0);
        m.edges.push_back({q, q, parse_rules(m, rules)});
        return conflicts(m).size();
    };
    EXPECT_EQ(count("a, X -> ~; b, X -> ~; a, Z -> ~; ~, Y -> ~"), 0u);
    EXPECT_EQ(count("a, X -> ~; a, X -> X"), 1u);
    EXPECT_EQ(count("a, X -> ~; ~, X -> ~"), 1u);
    EXPECT_EQ(count("a, X -> ~; a, ~ -> ~"), 1u);
    EXPECT_EQ(count("a, X -> a X; a, ~ -> a"), 0u);             // the same move, written twice
}

TEST(Model, ConflictsMatchTheDefinition)
{
    // at most one move for every state, input symbol and stack top
    std::mt19937 rng(9);
    int deterministic = 0;
    for (int round = 0; round < 3000; ++round)
    {
        const Machine m = random_pda(rng);
        bool choice = false;
        for (const State & q : m.states)
            for (const std::string & a : input_alphabet(m))
                for (const std::string & top : work_alphabet(m))
                {
                    std::set< std::tuple< std::string, int, std::vector< std::string > > > moves;
                    for (const Edge & e : m.edges)
                        for (const Rule & r : e.rules)
                        {
                            if (e.from != q.id || (!r.read.empty() && r.read != a)) continue;
                            if (!r.pop.empty() && r.pop != top) continue;
                            std::vector< std::string > push = r.push;
                            if (r.pop.empty()) push.push_back(top);
                            moves.insert({r.read, e.to, push});
                        }
                    choice = choice || moves.size() > 1;
                }
        EXPECT_EQ(conflicts(m).empty(), !choice);
        deterministic += !choice;
    }
    EXPECT_GT(deterministic, 100);
    EXPECT_LT(deterministic, 2900);
}

//-----------------------------------------------------------------------------
// Descriptions
//-----------------------------------------------------------------------------
TEST(Examples, SayWhatTheyAreFor)
{
    for (Kind kind : {Kind::DFA, Kind::NFA, Kind::PDA, Kind::TM})
        for (const MachineExample & ex : machine_examples(kind))
            EXPECT_GT(ex.machine.description.size(), 20u) << ex.title;
    for (const auto & list : {grammar_examples(), regex_examples()})
        for (const TextExample & ex : list) EXPECT_GT(ex.description.size(), 20u) << ex.title;
}

TEST(Convert, KeepsTheDescription)
{
    Machine m = machine_examples(Kind::NFA)[0].machine;
    m.description = "Ends in 01.";
    const Machine d = nfa_to_dfa(m).machine;
    EXPECT_EQ(d.description, m.description);
    for (auto f : {dfa_to_nfa, minimize, complete, renumber})
        EXPECT_EQ(f(d).machine.description, m.description);
    // the complement is another language, and its complement the first one again
    const Machine c = complement(d).machine;
    EXPECT_EQ(c.description, "The opposite of this machine:\nEnds in 01.");
    EXPECT_EQ(complement(c).machine.description, m.description);
}

//-----------------------------------------------------------------------------
// LaTeX
//-----------------------------------------------------------------------------
TEST(Latex, NamesAndSymbols)
{
    const std::pair< const char *, const char * > known[] = {
        {"q", "q"}, {"q0", "q_0"}, {"q10", "q_{10}"}, {"q_1", "q_1"}, {"q₁₂", "q_{12}"}, {"p'", "p'"},
        {"q0'", "q_0'"}, {"0", "0"}, {"10", "10"}, {"even", "\\mathit{even}"}, {"ε", "\\epsilon"},
        {"{q0, q1}", "\\{q_0, q_1\\}"}, {"{q0,q1}", "\\{q_0, q_1\\}"}, {"σa", "\\sigma a"},
        {"a_b", "a\\_b"}, {"50%", "50\\%"}, {"#", "\\#"}, {"$", "\\$"}, {"&", "\\&"},
        {"\\", "\\backslash"}, {"a b", "a\\ b"}, {"+", "{+}"}, {"(", "{(}"}, {",", "{,}"}, {"é", "\\mbox{é}"}};
    for (const auto & k : known) EXPECT_EQ(latex_math(k.first), k.second) << k.first;
}

TEST(Latex, PictureInTheStyleOfTheHandout)
{
    Machine m;
    m.kind = Kind::NFA;
    m.add_state(100, 100);
    m.add_state(250, 0);
    m.add_state(250, 200);
    m.start = 0;
    m.states[2].accepting = true;
    m.edges = {{0, 1, parse_rules(m, "a")}, {1, 0, parse_rules(m, "0, 1")}, {0, 2, parse_rules(m, "~")},
               {2, 2, parse_rules(m, "b")}, {1, 1, parse_rules(m, "c")}};
    ArrowShapes shapes;
    shapes[{0, 1}].bend = 30;
    shapes[{1, 0}].bend = 14;
    shapes[{0, 2}].right = true;
    shapes[{0, 2}].label = 0.3;
    shapes[{2, 2}].loop = 270;
    shapes[{1, 1}].loop = 45;
    EXPECT_EQ(latex_picture(m, shapes),
              "% needs \\usepackage{tikz} and \\usetikzlibrary{arrows,automata}\n"
              "\\begin{tikzpicture}[>=triangle 60,shorten >=1pt,node distance=2cm,auto,initial text=,\n"
              "                    double distance=2pt]\n"
              "\\node[state,initial]   (q_0) at (0,0)  {$q_0$};\n"
              "\\node[state]           (q_1) at (3,2)  {$q_1$};\n"
              "\\node[state,accepting] (q_2) at (3,-2) {$q_2$};\n"
              "\n"
              "\\path[->] (q_0) edge [bend left] node {$a$} (q_1)\n"
              "          (q_1) edge [bend left=15] node {$0, 1$} (q_0)\n"
              "          (q_0) edge node[swap,pos=0.3] {$\\epsilon$} (q_2)\n"
              "          (q_2) edge [loop below] node {$b$} ()\n"
              "          (q_1) edge [out=60,in=30,loop] node[above right] {$c$} ()\n"
              ";\n"
              "\\end{tikzpicture}\n");

    const std::string document = latex_document(m, shapes);
    EXPECT_EQ(document.find("\\documentclass{article}"), 0u);
    EXPECT_NE(document.find("\\begin{center}\n\\begin{tikzpicture}"), std::string::npos);
    EXPECT_EQ(document.find("resizebox"), std::string::npos);
    m.states[1].x = 2000;                                   // wider than a page
    EXPECT_NE(latex_document(m, shapes).find("resizebox"), std::string::npos);
}

TEST(Latex, OtherMachines)
{
    Machine m;
    m.kind = Kind::PDA;
    m.add_state(0, 0);
    m.edges = {{0, 0, parse_rules(m, "0, Z -> XZ\n~, ~ -> ~")}};
    std::string t = latex_picture(m, {});
    EXPECT_NE(t.find("node[align=center] {$0, Z \\to XZ$ \\\\ $\\epsilon, \\epsilon \\to \\epsilon$} ()"),
              std::string::npos) << t;

    m.kind = Kind::TM;
    m.edges[0].rules = parse_rules(m, "0 -> X, R");
    t = latex_picture(m, {});
    EXPECT_NE(t.find("[loop above] node {$0 \\to X, R$} ()"), std::string::npos) << t;

    // names that TikZ cannot use, and the same name twice
    m.states[0].name = "a, b";
    m.add_state(100, 0);
    m.states[1].name = "a, b";
    t = latex_picture(m, {});
    EXPECT_NE(t.find("(state 0)"), std::string::npos) << t;
    EXPECT_NE(t.find("(state 1)"), std::string::npos) << t;

    EXPECT_NE(latex_picture(Machine(), {}).find("\\end{tikzpicture}"), std::string::npos);     // empty
}
