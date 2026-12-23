//=============================================================================
// test_core.cpp -- GoogleTest tests of src/core (no GUI, no Qt)
//=============================================================================
#include "bridge.h"
#include "examples.h"
#include "grammar.h"
#include "layout.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <regex>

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
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "a eps")), "a, ε");
    EXPECT_EQ(parse_rules(m, "").at(0).read, "");

    m.kind = Kind::PDA;
    m.bottom = "Z0";
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "0, Z0 -> XZ0 ; 1,X/ε\neps, X → Y, X")),
             "0, Z0 → X Z0\n1, X → ε\nε, X → YX");
    EXPECT_ANY_THROW(parse_rules(m, "0 -> X"));
    EXPECT_ANY_THROW(parse_rules(m, "0, -> X"));
    EXPECT_ANY_THROW(parse_rules(m, "nonsense"));

    m.kind = Kind::TM;
    EXPECT_EQ(rules_text(m.kind, parse_rules(m, "0 -> X, R; 1/1,l; Y -> R")),
             "0 → X, R\n1 → 1, L\nY → Y, R");
    EXPECT_ANY_THROW(parse_rules(m, "0 -> X"));
    EXPECT_ANY_THROW(parse_rules(m, "0 -> X, S"));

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
        EXPECT_TRUE(run_regex(ex.text, ex.input).accepted);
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
    EXPECT_EQ(t.steps.back().state, "∅");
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
        EXPECT_TRUE(accepts(regex_to_nfa(ex.text).machine, ex.input));
        EXPECT_TRUE(accepts(regex_to_dfa(ex.text).machine, ex.input));
        EXPECT_EQ(accepts(regex_to_dfa(ex.text).machine, ""), run_regex(ex.text, "").accepted);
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
    loop.edges.push_back({q, q, parse_rules(loop, "B -> X, R")});
    const Trace t = run(loop, "");
    EXPECT_TRUE(t.verdict == Verdict::UNDECIDED);
    EXPECT_EQ(t.steps.size(), TM_SHOWN_STEPS + 1);
    loop.alphabet = {"B"};
    EXPECT_ANY_THROW(run(loop, ""));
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
