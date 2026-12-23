// Tests for DFA.h
#include "test.h"

typedef std::string S_t;
typedef std::string Q_t;
typedef DFA< S_t, Q_t > M_t;

// the DFA from the project description
static M_t example()
{
    S_t a = "a", b = "b";
    Q_t q0 = "q0", q1 = "q1", q2 = "q2";
    M_t::Delta_type delta;
    delta[{q0, a}] = q0;
    delta[{q0, b}] = q1;
    delta[{q1, a}] = q1;
    delta[{q1, b}] = q2;
    delta[{q2, a}] = q0;
    delta[{q2, b}] = q2;
    return M_t({a, b}, {q0, q1, q2}, q0, {q2}, delta);
}

// DFA<char,int> from a transition table: table[q][a - 'a']
static DFA< char, int > from_table(const std::vector< std::vector< int > > & table,
                                   const std::unordered_set< int > & F,
                                   const std::string & alphabet = "ab")
{
    DFA< char, int >::Delta_type delta;
    std::unordered_set< int > Q;
    for (std::size_t q = 0; q < table.size(); ++q)
    {
        Q.insert(int(q));
        for (std::size_t a = 0; a < alphabet.size(); ++a)
            delta[{int(q), alphabet[a]}] = table[q][a];
    }
    std::unordered_set< char > Sigma(alphabet.begin(), alphabet.end());
    return DFA< char, int >(Sigma, Q, 0, F, delta);
}

static DFA< char, int > random_dfa(std::mt19937 & rng, int n, const std::string & alphabet)
{
    std::vector< std::vector< int > > table(n, std::vector< int >(alphabet.size()));
    for (auto & row : table)
        for (auto & x : row) x = int(rng() % n);
    std::unordered_set< int > F;
    for (int q = 0; q < n; ++q)
        if (rng() % 3 == 0) F.insert(q);
    return from_table(table, F, alphabet);
}

// number of Myhill-Nerode classes of the reachable states (Moore's
// algorithm), an independent check of Hopcroft's algorithm
static std::size_t moore_count(const DFA< char, int > & M)
{
    auto R = M.renumber();
    int n = int(R.size());
    std::vector< char > syms;
    for (char c : automata_detail::sorted< char >(R.Sigma())) syms.push_back(c);
    std::vector< int > cls(n);
    for (int q = 0; q < n; ++q) cls[q] = is_member(q, R.F()) ? 1 : 0;
    for (;;)
    {
        std::map< std::vector< int >, int > sig;
        std::vector< int > next(n);
        for (int q = 0; q < n; ++q)
        {
            std::vector< int > s{cls[q]};
            for (char a : syms) s.push_back(cls[R.delta(q, a)]);
            auto it = sig.emplace(s, int(sig.size())).first;
            next[q] = it->second;
        }
        std::size_t before = std::set< int >(cls.begin(), cls.end()).size();
        cls = next;
        if (sig.size() == before) return sig.size();
    }
}

static void test_example()
{
    M_t M = example();
    std::vector< S_t > w{"a", "b", "a", "a"};
    CHECK(!M(w));
    CHECK(M(std::vector< S_t >{"b", "b"}));
    CHECK(M(std::list< S_t >{"a", "b", "a", "b"}));
    CHECK(M({"b", "a", "b"}));
    CHECK(!M({}));
    CHECK(!M({"a", "c"}));                         // c is not in Sigma
    CHECK_EQ(M.delta("q1", "b"), "q2");
    CHECK_EQ(M.delta_hat("q0", w), "q1");
    CHECK_EQ(M.size(), 3u);

    // M.IDs(w) in the format of the project description
    std::string ids;
    for (const auto & id : M.IDs(w)) ids += std::to_string(id) + "\n";
    CHECK_EQ(ids,
             "(q0, [a, b, a, a])\n"
             "(q0, [b, a, a])\n"
             "(q1, [a, a])\n"
             "(q1, [a])\n"
             "(q1, [])\n");
    CHECK_EQ(M.IDs(std::vector< S_t >{"b", "x", "b"}).size(), 2u);   // stops at x

    CHECK_EQ(M.str(),
             "Sigma: {a, b}\n"
             "Q:     {q0, q1, q2}\n"
             "q0:    q0\n"
             "F:     {q2}\n"
             "delta:\n"
             "          a   b\n"
             "  ->  q0  q0  q1\n"
             "      q1  q1  q2\n"
             "    * q2  q0  q2\n");
}

static void test_validation()
{
    M_t::Delta_type d;
    d[{"p", "a"}] = "p";
    CHECK_THROWS(M_t({"a"}, {"p"}, "q", {}, d), std::invalid_argument);      // q0 not in Q
    CHECK_THROWS(M_t({"a"}, {"p"}, "p", {"r"}, d), std::invalid_argument);   // F not in Q
    CHECK_THROWS(M_t({"a", "b"}, {"p"}, "p", {}, d), std::invalid_argument); // not total
    M_t::Delta_type d2 = d;
    d2[{"p", "c"}] = "p";
    CHECK_THROWS(M_t({"a"}, {"p"}, "p", {}, d2), std::invalid_argument);     // c not in Sigma
    M_t::Delta_type d3;
    d3[{"p", "a"}] = "zzz";
    CHECK_THROWS(M_t({"a"}, {"p"}, "p", {}, d3), std::invalid_argument);     // target not in Q
    CHECK_THROWS(example().delta("q9", "a"), std::out_of_range);
    M_t ok({"a"}, {"p"}, "p", {"p"}, d);
    CHECK(ok({"a", "a"}));
}

static void test_closure()
{
    M_t M = example();
    // N: even number of a's
    M_t::Delta_type d;
    d[{"e", "a"}] = "o"; d[{"e", "b"}] = "e";
    d[{"o", "a"}] = "e"; d[{"o", "b"}] = "o";
    M_t N({"a", "b"}, {"e", "o"}, "e", {"e"}, d);

    auto notM = ~M;
    auto MandN = M & N;
    auto MorN = M | N;
    auto MminusN = M - N;
    CHECK_EQ(MandN.size(), 6u);
    for (const auto & w : test::all_words< S_t >({"a", "b"}, 8))
    {
        CHECK_EQ(notM(w), !M(w));
        CHECK_EQ(MandN(w), M(w) && N(w));
        CHECK_EQ(MorN(w), M(w) || N(w));
        CHECK_EQ(MminusN(w), M(w) && !N(w));
    }
    CHECK(is_member(std::make_pair(Q_t("q2"), Q_t("e")), MandN.F()));
    CHECK((M & notM).is_empty());
    CHECK(!M.is_empty());
    CHECK((M | notM).complement().is_empty());

    // intersection uses the common alphabet
    M_t::Delta_type d2;
    d2[{"s", "b"}] = "s"; d2[{"s", "c"}] = "s";
    M_t K({"b", "c"}, {"s"}, "s", {"s"}, d2);
    auto MK = M & K;
    CHECK(MK.Sigma() == std::unordered_set< S_t >{"b"});
    CHECK(MK({"b", "b"}));
    CHECK(!MK({"b"}));
    CHECK_THROWS(M | K, std::invalid_argument);
}

static void test_minimize()
{
    // binary numbers divisible by 3, with redundant copies of every state
    // states 0,3 = remainder 0; 1,4 = remainder 1; 2,5 = remainder 2
    std::vector< std::vector< int > > table(6, std::vector< int >(2));
    for (int q = 0; q < 6; ++q)
        for (int b = 0; b < 2; ++b)
        {
            int r = (2 * (q % 3) + b) % 3;
            table[q][b] = r + 3 * ((q + b) % 2);
        }
    auto M = from_table(table, {0, 3}, "01");
    auto Mmin = M.minimize();
    CHECK_EQ(Mmin.size(), 3u);
    CHECK(Mmin.equivalent(M));
    for (const auto & w : test::all_words< char >({'0', '1'}, 10))
    {
        int value = 0;
        for (char c : w) value = 2 * value + (c - '0');
        CHECK_EQ(Mmin(w), value % 3 == 0);
    }
    CHECK(is_member(std::unordered_set< int >{0, 3}, Mmin.Q()));
    CHECK(Mmin.q0() == (std::unordered_set< int >{0, 3}));

    // unreachable states are removed
    auto U = from_table({{0, 0}, {1, 0}}, {0, 1});
    CHECK_EQ(U.minimize().size(), 1u);
    CHECK_EQ(U.reachable().size(), 1u);

    // minimizing the example (already minimal)
    CHECK_EQ(example().minimize().size(), 3u);
    CHECK_EQ(std::to_string(example().minimize().Q()), "{{q0}, {q1}, {q2}}");

    // empty and universal languages
    CHECK_EQ(from_table({{1, 0}, {1, 1}}, {}).minimize().size(), 1u);
    CHECK_EQ(from_table({{1, 0}, {1, 1}}, {0, 1}).minimize().size(), 1u);
    auto E = DFA< char, int >({}, {0}, 0, {0}, {});
    CHECK(E({}));
    CHECK_EQ(E.minimize().size(), 1u);

    // random DFAs: minimize is equivalent and has the Myhill-Nerode size
    std::mt19937 rng(12345);
    for (int trial = 0; trial < 300; ++trial)
    {
        std::string alphabet = (trial % 3 == 0) ? "abc" : "ab";
        auto R = random_dfa(rng, 1 + int(rng() % 12), alphabet);
        auto Rmin = R.minimize();
        CHECK(Rmin.equivalent(R));
        CHECK_EQ(Rmin.size(), moore_count(R));
        CHECK(Rmin.minimize().size() == Rmin.size());
        auto Rn = Rmin.renumber();
        CHECK(Rn.equivalent(R));
        CHECK(R.complement().minimize().size() == Rmin.size());
    }
}

static void test_other()
{
    M_t M = example();

    // renumber and map_states
    auto R = M.renumber();
    CHECK_EQ(R.q0(), 0);
    CHECK(R.equivalent(M));
    auto P = M.map_states([](const Q_t & q) { return "p" + q.substr(1); });
    CHECK(is_member(std::string("p2"), P.F()));
    CHECK(P.equivalent(M));
    CHECK_THROWS(M.map_states([](const Q_t &) { return 0; }), std::invalid_argument);

    // distinguishing word / equivalence
    auto w = M.distinguishing_word(M.complement());
    CHECK(w.has_value() && w->empty());
    CHECK(!M.distinguishing_word(M.minimize()).has_value());

    // accepted_words in shortlex order
    auto words = M.accepted_words(3);
    CHECK_EQ(words.size(), 4u);
    CHECK_EQ(std::to_string(words), "[[b, b], [a, b, b], [b, a, b], [b, b, b]]");

    // to_NFA
    auto N = M.to_NFA();
    for (const auto & x : test::all_words< S_t >({"a", "b"}, 6)) CHECK_EQ(N(x), M(x));

    // states that are pairs, symbols that are ints
    typedef std::pair< int, int > PQ;
    DFA< int, PQ >::Delta_type d;
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
        {
            d[{{i, j}, 0}] = {1 - i, j};
            d[{{i, j}, 1}] = {i, 1 - j};
        }
    DFA< int, PQ > D({0, 1}, {{0, 0}, {0, 1}, {1, 0}, {1, 1}}, {0, 0}, {{0, 0}}, d);
    CHECK(D({0, 1, 1, 0}));
    CHECK(!D({0, 1, 1}));
    CHECK_EQ(D.minimize().size(), 4u);
    CHECK_EQ(std::to_string(D.IDs(std::vector< int >{0, 1}).back()), "((1, 1), [])");

    // DFA<char, ...> accepts std::string words directly
    auto C = from_table({{1, 0}, {1, 0}}, {1});                      // ends with a
    CHECK(C(std::string("bba")));
    CHECK(!C(std::string("ab")));
}

int main(int, char * argv[])
{
    test_example();
    test_validation();
    test_closure();
    test_minimize();
    test_other();
    return test::report(argv[0]);
}
