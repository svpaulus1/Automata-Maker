// Tests for PDA.h
#include "test.h"

typedef PDA< char, std::string, char > P_t;

// {0^n 1^n : n >= 1}, accepting by final state
static P_t zeros_ones()
{
    P_t::Delta_type d;
    P_t::Epsilon_type e;
    d[{"q0", '0', 'Z'}] = {{"q0", {'X', 'Z'}}};
    d[{"q0", '0', 'X'}] = {{"q0", {'X', 'X'}}};
    d[{"q0", '1', 'X'}] = {{"q1", {}}};
    d[{"q1", '1', 'X'}] = {{"q1", {}}};
    e[{"q1", 'Z'}] = {{"q2", {'Z'}}};
    return P_t({'0', '1'}, {'X', 'Z'}, {"q0", "q1", "q2"}, "q0", 'Z', {"q2"}, d, e);
}

// {w w^R : w in {0,1}*} (HMU Example 6.2), by final state or empty stack
static P_t palindromes(P_t::Acceptance mode)
{
    P_t::Delta_type d;
    P_t::Epsilon_type e;
    for (char a : {'0', '1'})
    {
        for (char X : {'0', '1', 'Z'})
            d[{"q0", a, X}] = {{"q0", {a, X}}};          // push
        d[{"q1", a, a}] = {{"q1", {}}};                    // pop matching
    }
    for (char X : {'0', '1', 'Z'}) e[{"q0", X}] = {{"q1", {X}}};   // guess the middle
    if (mode == P_t::FINAL_STATE) e[{"q1", 'Z'}] = {{"q2", {'Z'}}};
    else e[{"q1", 'Z'}] = {{"q1", {}}};
    return P_t({'0', '1'}, {'0', '1', 'Z'}, {"q0", "q1", "q2"}, "q0", 'Z', {"q2"}, d, e, mode);
}

static void test_basic()
{
    P_t P = zeros_ones();
    for (const auto & w : test::all_words< char >({'0', '1'}, 10))
    {
        std::size_t n = w.size() / 2;
        bool expected = !w.empty() && w.size() % 2 == 0;
        for (std::size_t i = 0; i < w.size(); ++i)
            expected = expected && w[i] == (i < n ? '0' : '1');
        CHECK_EQ(P(w), expected);
    }
    CHECK(!P(std::string("0a1")));

    std::string ids;
    for (const auto & id : P.IDs(std::string("0011"))) ids += std::to_string(id) + "\n";
    CHECK_EQ(ids,
             "(q0, [0, 0, 1, 1], [Z])\n"
             "(q0, [0, 1, 1], [X, Z])\n"
             "(q0, [1, 1], [X, X, Z])\n"
             "(q1, [1], [X, Z])\n"
             "(q1, [], [Z])\n"
             "(q2, [], [Z])\n");
    CHECK(P.IDs(std::string("001")).empty());

    // validation
    P_t::Delta_type d;
    d[{"q0", '0', 'Y'}] = {{"q0", {}}};
    CHECK_THROWS(P_t({'0'}, {'Z'}, {"q0"}, "q0", 'Z', {}, d), std::invalid_argument);
    CHECK_THROWS(P_t({'0'}, {'Z'}, {"q0"}, "q0", 'Y', {}, {}), std::invalid_argument);
    CHECK_THROWS(P_t({'0'}, {'Z'}, {"q0"}, "q9", 'Z', {}, {}), std::invalid_argument);
}

static void test_nondeterminism()
{
    P_t F = palindromes(P_t::FINAL_STATE);
    P_t E = palindromes(P_t::EMPTY_STACK);
    for (const auto & w : test::all_words< char >({'0', '1'}, 10))
    {
        std::vector< char > r(w.rbegin(), w.rend());
        bool expected = w.size() % 2 == 0 && w == r;
        CHECK_EQ(F(w), expected);
        CHECK_EQ(E(w), expected);
        if (expected && w.size() <= 6)
        {
            auto ids = E.IDs(w);
            CHECK(!ids.empty() && std::get< 2 >(ids.back()).empty());
            CHECK(std::get< 1 >(ids.back()).empty());
        }
    }
}

static void test_epsilon_loops()
{
    // Epsilon moves can push X's forever; the PDA then pops one X per 'a'
    // and accepts with Z on top.  L = a*.  A breadth-first simulation of
    // all computations would never terminate on a rejected word.
    P_t::Delta_type d;
    P_t::Epsilon_type e;
    e[{"p", 'Z'}] = {{"p", {'X', 'Z'}}, {"r", {'Z'}}};
    e[{"p", 'X'}] = {{"p", {'X', 'X'}}, {"r", {'X'}}};
    d[{"r", 'a', 'X'}] = {{"r", {}}};
    e[{"r", 'Z'}] = {{"f", {'Z'}}};
    P_t P({'a', 'b'}, {'X', 'Z'}, {"p", "r", "f"}, "p", 'Z', {"f"}, d, e);
    for (std::size_t n = 0; n <= 12; ++n)
    {
        CHECK(P(std::string(n, 'a')));
        CHECK(!P(std::string(n, 'a') + "b"));
    }
    CHECK_EQ(P.IDs(std::string("aa")).size(), 7u);

    // a PDA that loops on epsilon moves without ever accepting
    P_t::Epsilon_type loop;
    loop[{"s", 'Z'}] = {{"s", {'Z', 'Z'}}};
    loop[{"s", 'Z'}].insert({"s", {}});
    P_t L({'a'}, {'Z'}, {"s", "t"}, "s", 'Z', {"t"}, {}, loop);
    CHECK(!L(std::string("")));
    CHECK(!L(std::string("a")));
    P_t L2({'a'}, {'Z'}, {"s", "t"}, "s", 'Z', {"t"}, {}, loop, P_t::EMPTY_STACK);
    CHECK(L2(std::string("")));
    CHECK(!L2(std::string("a")));
}

static void test_long_pushes()
{
    // {a^n b^(3n)}: each a pushes three A's
    P_t::Delta_type d;
    P_t::Epsilon_type e;
    d[{"q", 'a', 'Z'}] = {{"q", {'A', 'A', 'A', 'Z'}}};
    d[{"q", 'a', 'A'}] = {{"q", {'A', 'A', 'A', 'A'}}};
    d[{"q", 'b', 'A'}] = {{"r", {}}};
    d[{"r", 'b', 'A'}] = {{"r", {}}};
    e[{"q", 'Z'}] = {{"f", {'Z'}}};
    e[{"r", 'Z'}] = {{"f", {'Z'}}};
    P_t P({'a', 'b'}, {'A', 'Z'}, {"q", "r", "f"}, "q", 'Z', {"f"}, d, e);
    for (const auto & w : test::all_words< char >({'a', 'b'}, 9))
    {
        std::size_t na = 0;
        while (na < w.size() && w[na] == 'a') ++na;
        bool expected = w.size() == 4 * na;
        for (std::size_t i = na; i < w.size(); ++i) expected = expected && w[i] == 'b';
        CHECK_EQ(P(w), expected);
    }
    CHECK_EQ(P.IDs(std::string("abbb")).size(), 6u);
}

static void test_other_types()
{
    // states are pairs, stack symbols are ints, input symbols are strings
    typedef PDA< std::string, std::pair< int, int >, int > Q_t;
    Q_t::Delta_type d;
    Q_t::Epsilon_type e;
    d[{{0, 0}, "push", 0}] = {{{0, 0}, {1, 0}}};
    d[{{0, 0}, "push", 1}] = {{{0, 0}, {1, 1}}};
    d[{{0, 0}, "pop", 1}] = {{{0, 0}, {}}};
    e[{{0, 0}, 0}] = {{{1, 1}, {0}}};
    Q_t P({"push", "pop"}, {0, 1}, {{0, 0}, {1, 1}}, {0, 0}, 0, {{1, 1}}, d, e);
    CHECK(P(std::vector< std::string >{"push", "push", "pop", "pop"}));
    CHECK(!P(std::vector< std::string >{"push", "pop", "pop"}));
    CHECK(!P(std::vector< std::string >{"push"}));
    CHECK(P(std::vector< std::string >{}));
}

int main(int, char * argv[])
{
    test_basic();
    test_nondeterminism();
    test_epsilon_loops();
    test_long_pushes();
    test_other_types();
    return test::report(argv[0]);
}
