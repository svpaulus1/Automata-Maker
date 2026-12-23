//=============================================================================
// demo.cpp -- a tour of the automata library
//
//   make demo
//=============================================================================
#include "automata.h"

static void section(const std::string & title)
{
    std::cout << "\n==== " << title << " " << std::string(70 - title.size(), '=') << "\n";
}

//-----------------------------------------------------------------------------
static void demo_stl_util()
{
    section("STL_util: to_string, hash, set operations");
    std::cout << std::to_string(std::make_pair(std::make_pair(42, 43), 44)) << '\n';
    std::cout << std::to_string(std::vector< std::pair< int, char > >{{1, 'a'}, {2, 'b'}}) << '\n';
    std::cout << std::to_string(std::unordered_map< std::pair< int, int >, int >{
                     {{42, 1}, 2}, {{43, 2}, 3}, {{44, 3}, 4}}) << '\n';

    std::unordered_set< std::unordered_set< int > > A{{1, 2}, {2, 3}}, B{{3, 2}, {2, 1}};
    std::cout << A << " == " << B << " : " << std::boolalpha << (A == B) << '\n';

    std::unordered_set< int > X{1, 2, 3}, Y{2, 3, 4};
    std::cout << "X | Y = " << (X | Y) << ",  X & Y = " << (X & Y)
              << ",  X - Y = " << (X - Y) << '\n';
    std::cout << "crossprod({1,2}, {a}) = "
              << crossprod(std::unordered_set< int >{1, 2}, std::unordered_set< char >{'a'}) << '\n';
    std::cout << "powset({1,2,3}) = " << powset(X) << '\n';

    std::unordered_set< std::string > Q{"q0", "q1", "q2", "q100"};
    auto less = [](const auto & lhs, const auto & rhs)
    {
        return std::stoi(lhs.substr(1)) < std::stoi(rhs.substr(1));
    };
    std::cout << std::to_string(Q) << "  ordered: " << std::to_string(Q, less) << '\n';
}

//-----------------------------------------------------------------------------
static void demo_dfa()
{
    section("DFA");
    typedef std::string S_t;
    typedef std::string Q_t;
    typedef std::pair< Q_t, S_t > Q_t_S_t;
    typedef std::unordered_map< Q_t_S_t, Q_t > D_t;

    S_t a = "a", b = "b";
    Q_t q0 = "q0", q1 = "q1", q2 = "q2";
    std::unordered_set< S_t > S{a, b};
    std::unordered_set< Q_t > Q{q0, q1, q2};
    std::unordered_set< Q_t > F{q2};
    D_t delta;
    delta[{q0, a}] = q0;
    delta[{q0, b}] = q1;
    delta[{q1, a}] = q1;
    delta[{q1, b}] = q2;
    delta[{q2, a}] = q0;
    delta[{q2, b}] = q2;
    DFA< S_t, Q_t > M(S, Q, q0, F, delta);

    std::vector< S_t > w{a, b, a, a};
    std::cout << M;
    std::cout << "M(w) = " << M(w) << '\n';
    std::cout << w << '\n';
    for (const auto & id : M.IDs(w)) std::cout << id << '\n';

    std::cout << "\ncomplement:\n" << M.complement();

    // N: an even number of a's
    D_t d2;
    d2[{"e", a}] = "o"; d2[{"e", b}] = "e";
    d2[{"o", a}] = "e"; d2[{"o", b}] = "o";
    DFA< S_t, Q_t > N(S, {"e", "o"}, "e", {"e"}, d2);
    auto MN = M & N;
    std::cout << "\nintersection with 'even number of a's':\n" << MN;
    std::cout << "accepted words of length <= 4: " << MN.accepted_words(4) << '\n';
}

//-----------------------------------------------------------------------------
static void demo_minimize()
{
    section("DFA minimization");
    // binary numbers divisible by 3, with every state duplicated
    DFA< char, int >::Delta_type delta;
    std::unordered_set< int > Q, F{0, 3};
    for (int q = 0; q < 6; ++q)
    {
        Q.insert(q);
        for (char c : {'0', '1'})
        {
            int r = (2 * (q % 3) + (c - '0')) % 3;
            delta[{q, c}] = r + 3 * ((q + c) % 2);
        }
    }
    DFA< char, int > M({'0', '1'}, Q, 0, F, delta);
    std::cout << M << "\nminimized:\n" << M.minimize()
              << "\nrenumbered:\n" << M.minimize().renumber();
}

//-----------------------------------------------------------------------------
static void demo_nfa()
{
    section("NFA");
    typedef NFA< char, std::string > N_t;
    N_t::Delta_type delta;
    delta[{"q0", '0'}] = {"q0", "q1"};
    delta[{"q0", '1'}] = {"q0"};
    delta[{"q1", '1'}] = {"q2"};
    N_t N({'0', '1'}, {"q0", "q1", "q2"}, "q0", {"q2"}, delta);   // ends in 01

    std::cout << N;
    for (const auto & id : N.IDs(std::string("1001"))) std::cout << id << '\n';
    std::cout << "\nsubset construction:\n" << N.to_DFA();
    std::cout << "\nstate elimination: " << N.to_regex() << '\n';

    auto star = N.star();
    std::cout << "\nstar (states are pairs (tag, q)):\n" << star;
    std::cout << "star(\"0101\") = " << star(std::string("0101"))
              << ", star(\"011\") = " << star(std::string("011")) << '\n';
}

//-----------------------------------------------------------------------------
static void demo_regex()
{
    section("Regex");
    auto r = Regex< char >::parse("(a|b)*abb");
    std::cout << "r = " << r << '\n';
    for (std::string w : {"abb", "aabb", "abab"})
        std::cout << "  r(" << w << ") = " << r(w) << '\n';
    std::cout << "derivative by a: " << r.derivative('a') << '\n';

    auto N = r.to_NFA();
    std::cout << "Thompson NFA: " << N.size() << " states\n";
    auto D = N.to_DFA().minimize().renumber();
    std::cout << "minimal DFA:\n" << D;
    std::cout << "back to a regex: " << D.to_NFA().to_regex() << '\n';

    typedef Regex< std::string > RS;
    RS tokens = RS::parse("<if> <cond> <then> (<stmt>)+ <fi>");
    std::cout << "\nmulti-character symbols: " << tokens << '\n';
    std::cout << "  " << tokens(std::vector< std::string >{"if", "cond", "then", "stmt", "fi"}) << '\n';
}

//-----------------------------------------------------------------------------
static void demo_cfg()
{
    section("CFG and CYK");
    auto G = CFG< std::string >::from_string(
        "S -> A B | B C\n"
        "A -> B A | a\n"
        "B -> C C | b\n"
        "C -> A B | a\n");
    std::cout << G;
    std::vector< std::string > w{"b", "a", "a", "b", "a"};
    std::cout << "CYK table for " << w << " (row = length):\n";
    auto table = G.CYK_table(w);
    for (std::size_t len = table.size(); len >= 1; --len)
        std::cout << "  " << len << ": " << table[len - 1] << '\n';
    std::cout << "parse tree: " << *G.parse_tree(w) << '\n';

    auto E = CFG< char >::from_string("S -> ( S ) S | ε");
    std::cout << "\nbalanced parentheses:\n" << E.parse_tree(std::string("(())()"))->pretty();
}

//-----------------------------------------------------------------------------
static void demo_slr()
{
    section("Shift-reduce (SLR(1)) parser");
    auto G = CFG< std::string >::from_string(
        "E -> E + T | T\n"
        "T -> T * F | F\n"
        "F -> ( E ) | id");
    SLRParser< std::string > P(G);
    std::cout << P.table_str();
    std::vector< std::string > w{"id", "*", "id", "+", "id"};
    for (const auto & step : P.trace(w)) std::cout << "  " << step << '\n';
    std::cout << *P.parse(w) << '\n';
}

//-----------------------------------------------------------------------------
static void demo_pda()
{
    section("PDA");
    typedef PDA< char, std::string, char > P_t;
    P_t::Delta_type delta;
    P_t::Epsilon_type eps;
    delta[{"q0", '0', 'Z'}] = {{"q0", {'X', 'Z'}}};
    delta[{"q0", '0', 'X'}] = {{"q0", {'X', 'X'}}};
    delta[{"q0", '1', 'X'}] = {{"q1", {}}};
    delta[{"q1", '1', 'X'}] = {{"q1", {}}};
    eps[{"q1", 'Z'}] = {{"q2", {'Z'}}};
    P_t P({'0', '1'}, {'X', 'Z'}, {"q0", "q1", "q2"}, "q0", 'Z', {"q2"}, delta, eps);
    std::cout << P;
    for (std::string w : {"0011", "001", "0101"})
        std::cout << "P(" << w << ") = " << P(w) << '\n';
    for (const auto & id : P.IDs(std::string("0011"))) std::cout << id << '\n';

    auto G = CFG< char >::from_string("S -> a S b | ε");
    auto PG = G.to_PDA();
    std::cout << "\nPDA from the grammar S -> a S b | ε:\n" << PG;
    for (const auto & id : PG.IDs(std::string("ab"))) std::cout << id << '\n';
}

//-----------------------------------------------------------------------------
static void demo_tm()
{
    section("Turing machine");
    typedef TM< char, std::string > M_t;
    M_t::Delta_type d;
    d[{"q0", '0'}] = {"q1", 'X', M_t::R};
    d[{"q0", 'Y'}] = {"q3", 'Y', M_t::R};
    d[{"q1", '0'}] = {"q1", '0', M_t::R};
    d[{"q1", '1'}] = {"q2", 'Y', M_t::L};
    d[{"q1", 'Y'}] = {"q1", 'Y', M_t::R};
    d[{"q2", '0'}] = {"q2", '0', M_t::L};
    d[{"q2", 'X'}] = {"q0", 'X', M_t::R};
    d[{"q2", 'Y'}] = {"q2", 'Y', M_t::L};
    d[{"q3", 'Y'}] = {"q3", 'Y', M_t::R};
    d[{"q3", 'B'}] = {"q4", 'B', M_t::R};
    M_t M({'0', '1'}, {'0', '1', 'X', 'Y', 'B'}, {"q0", "q1", "q2", "q3", "q4"},
          "q0", 'B', {"q4"}, d);
    for (const auto & id : M.IDs(std::string("0011"))) std::cout << M_t::ID_str(id) << '\n';
    std::cout << "M(0011) = " << M(std::string("0011"))
              << ", M(0010) = " << M(std::string("0010")) << '\n';
}

int main()
{
    demo_stl_util();
    demo_dfa();
    demo_minimize();
    demo_nfa();
    demo_regex();
    demo_cfg();
    demo_slr();
    demo_pda();
    demo_tm();
    return 0;
}
