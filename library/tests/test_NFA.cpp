// Tests for NFA.h
#include "test.h"

typedef NFA< char, std::string > N_t;

// strings over {0,1} ending in 01 (HMU Example 2.6)
static N_t ends_in_01()
{
    N_t::Delta_type d;
    d[{"q0", '0'}] = {"q0", "q1"};
    d[{"q0", '1'}] = {"q0"};
    d[{"q1", '1'}] = {"q2"};
    return N_t({'0', '1'}, {"q0", "q1", "q2"}, "q0", {"q2"}, d);
}

// epsilon-NFA for decimal numbers (HMU Example 2.18):  [+-]? digits . digits
static N_t decimal()
{
    N_t::Delta_type d;
    N_t::Epsilon_type e;
    std::unordered_set< char > Sigma{'+', '-', '.'};
    for (char c = '0'; c <= '9'; ++c)
    {
        Sigma.insert(c);
        d[{"q1", c}] = {"q1", "q4"};
        d[{"q2", c}] = {"q3"};
        d[{"q3", c}] = {"q3"};
    }
    d[{"q0", '+'}] = {"q1"};
    d[{"q0", '-'}] = {"q1"};
    d[{"q1", '.'}] = {"q2"};
    d[{"q4", '.'}] = {"q3"};
    e["q0"] = {"q1"};
    e["q3"] = {"q5"};
    return N_t(Sigma, {"q0", "q1", "q2", "q3", "q4", "q5"}, "q0", {"q5"}, d, e);
}

// k-th symbol from the end is 1: k+1 states, the minimal DFA has 2^k states
static NFA< char, int > kth_from_end(int k)
{
    NFA< char, int >::Delta_type d;
    std::unordered_set< int > Q{0};
    d[{0, '0'}] = {0};
    d[{0, '1'}] = {0, 1};
    for (int i = 1; i <= k; ++i)
    {
        Q.insert(i);
        if (i < k) { d[{i, '0'}] = {i + 1}; d[{i, '1'}] = {i + 1}; }
    }
    return NFA< char, int >({'0', '1'}, Q, 0, {k}, d);
}

static NFA< char, int > random_nfa(std::mt19937 & rng, int n, bool with_eps)
{
    NFA< char, int >::Delta_type d;
    NFA< char, int >::Epsilon_type e;
    std::unordered_set< int > Q, F;
    for (int q = 0; q < n; ++q)
    {
        Q.insert(q);
        if (rng() % 3 == 0) F.insert(q);
        for (char a : {'a', 'b'})
            for (int p = 0; p < n; ++p)
                if (rng() % (n + 1) == 0) d[{q, a}].insert(p);
        if (with_eps)
            for (int p = 0; p < n; ++p)
                if (rng() % (2 * n + 2) == 0) e[q].insert(p);
    }
    return NFA< char, int >({'a', 'b'}, Q, 0, F, d, e);
}

static bool in_concat(const std::function< bool(const std::vector< char > &) > & A,
                      const std::function< bool(const std::vector< char > &) > & B,
                      const std::vector< char > & w)
{
    for (std::size_t i = 0; i <= w.size(); ++i)
        if (A(std::vector< char >(w.begin(), w.begin() + i))
            && B(std::vector< char >(w.begin() + i, w.end())))
            return true;
    return false;
}

static bool in_star(const std::function< bool(const std::vector< char > &) > & A,
                    const std::vector< char > & w)
{
    std::vector< char > ok(w.size() + 1, 0);       // ok[i]: w[0..i) in A*
    ok[0] = 1;
    for (std::size_t j = 1; j <= w.size(); ++j)
        for (std::size_t i = 0; i < j && !ok[j]; ++i)
            if (ok[i] && A(std::vector< char >(w.begin() + i, w.begin() + j))) ok[j] = 1;
    return ok[w.size()];
}

static void test_basic()
{
    N_t N = ends_in_01();
    CHECK(N(std::string("1101")));
    CHECK(!N(std::string("110")));
    CHECK(!N(std::string("")));
    CHECK(!N(std::string("0x1")));
    CHECK(N.delta("q0", '0') == (std::unordered_set< std::string >{"q0", "q1"}));
    CHECK(N.delta("q2", '0').empty());
    for (const auto & w : test::all_words< char >({'0', '1'}, 8))
    {
        bool expected = w.size() >= 2 && w[w.size() - 2] == '0' && w.back() == '1';
        CHECK_EQ(N(w), expected);
    }
    std::string ids;
    for (const auto & id : N.IDs(std::string("001"))) ids += std::to_string(id) + "\n";
    CHECK_EQ(ids,
             "({q0}, [0, 0, 1])\n"
             "({q0, q1}, [0, 1])\n"
             "({q0, q1}, [1])\n"
             "({q0, q2}, [])\n");

    N_t D = decimal();
    CHECK(D.eclose("q0") == (std::unordered_set< std::string >{"q0", "q1"}));
    for (std::string s : {"3.14", "+.5", "-12.", "7.0"}) CHECK(D(s));
    for (std::string s : {"", ".", "+", "3", "1.2.3", "+-1.0"}) CHECK(!D(s));
    CHECK_EQ(D.to_DFA().minimize().size(), 6u);

    // validation
    N_t::Delta_type d;
    d[{"p", 'x'}] = {"r"};
    CHECK_THROWS(N_t({'x'}, {"p"}, "p", {}, d), std::invalid_argument);
    N_t::Epsilon_type e;
    e["p"] = {"r"};
    CHECK_THROWS(N_t({'x'}, {"p"}, "p", {}, {}, e), std::invalid_argument);
    CHECK_THROWS(N_t({'x'}, {"p"}, "q", {}, {}), std::invalid_argument);
}

static void test_subset_construction()
{
    N_t N = ends_in_01();
    auto D = N.to_DFA();
    CHECK_EQ(D.size(), 3u);
    CHECK_EQ(std::to_string(D.Q()), "{{q0}, {q0, q1}, {q0, q2}}");
    for (const auto & w : test::all_words< char >({'0', '1'}, 8)) CHECK_EQ(D(w), N(w));

    for (int k = 1; k <= 8; ++k)
    {
        auto K = kth_from_end(k);
        CHECK_EQ(K.to_DFA().minimize().size(), std::size_t(1) << k);
    }

    std::mt19937 rng(777);
    for (int trial = 0; trial < 200; ++trial)
    {
        auto R = random_nfa(rng, 1 + int(rng() % 6), trial % 2 == 0);
        auto DR = R.to_DFA();
        for (const auto & w : test::all_words< char >({'a', 'b'}, 7)) CHECK_EQ(DR(w), R(w));
        CHECK(DR.minimize().equivalent(DR));
    }
}

static void test_closure()
{
    std::mt19937 rng(2024);
    for (int trial = 0; trial < 60; ++trial)
    {
        auto A = random_nfa(rng, 1 + int(rng() % 4), true);
        auto B = random_nfa(rng, 1 + int(rng() % 4), true);
        auto U = A | B;
        auto C = A + B;
        auto S = A.star();
        auto fa = [&](const std::vector< char > & w) { return A(w); };
        auto fb = [&](const std::vector< char > & w) { return B(w); };
        for (const auto & w : test::all_words< char >({'a', 'b'}, 6))
        {
            CHECK_EQ(U(w), A(w) || B(w));
            CHECK_EQ(C(w), in_concat(fa, fb, w));
            CHECK_EQ(S(w), in_star(fa, w));
        }
    }

    // the result types are NFA< char, std::pair< int, State > >
    N_t N = ends_in_01();
    auto NN = N.star();
    CHECK(is_member(std::make_pair(0, std::string("q0")), NN.Q()));
    CHECK(NN(std::string("")));
    CHECK(NN(std::string("0101")));
    CHECK(!NN(std::string("011")));
    auto flat = (N + N).renumber();
    CHECK(flat(std::string("0101")));
    CHECK(!flat(std::string("01")));
}

static void test_to_regex()
{
    auto r = ends_in_01().to_regex();
    CHECK_EQ(r.str(), "(0|1)*01");

    auto D = decimal().to_regex();
    for (std::string s : {"3.14", "+.5", "-12.", "7.0"}) CHECK(D(s));
    for (std::string s : {"", ".", "+", "3", "1.2.3"}) CHECK(!D(s));

    std::mt19937 rng(99);
    for (int trial = 0; trial < 150; ++trial)
    {
        auto R = random_nfa(rng, 1 + int(rng() % 5), trial % 2 == 0);
        auto re = R.to_regex();
        auto back = re.to_NFA(R.Sigma());
        CHECK(back.to_DFA().equivalent(R.to_DFA()));
        for (const auto & w : test::all_words< char >({'a', 'b'}, 6)) CHECK_EQ(re(w), R(w));
    }

    // empty language
    NFA< char, int > E({'a'}, {0, 1}, 0, {1}, {});
    CHECK_EQ(E.to_regex().str(), "∅");
}

static void test_other()
{
    N_t N = ends_in_01();
    auto R = N.renumber();
    CHECK_EQ(R.q0(), 0);
    CHECK(R.to_DFA().equivalent(N.to_DFA()));
    auto M = N.map_states([](const std::string & q) { return q + "'"; });
    CHECK(is_member(std::string("q2'"), M.F()));
    CHECK(M(std::string("101")));

    CHECK_EQ(N.str(),
             "Sigma: {0, 1}\n"
             "Q:     {q0, q1, q2}\n"
             "q0:    q0\n"
             "F:     {q2}\n"
             "delta:\n"
             "          0         1\n"
             "  ->  q0  {q0, q1}  {q0}\n"
             "      q1  {}        {q2}\n"
             "    * q2  {}        {}\n");

    auto S = N.delta_hat({"q0"}, std::string("0"));
    CHECK(S == (std::unordered_set< std::string >{"q0", "q1"}));
}

int main(int, char * argv[])
{
    test_basic();
    test_subset_construction();
    test_closure();
    test_to_regex();
    test_other();
    return test::report(argv[0]);
}
