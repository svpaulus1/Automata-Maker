// Tests for STL_util.h: to_string, hash, operator<<, set operations.
#include "test.h"

// A user-defined type used as an element / state.
struct Point
{
    int x, y;
    bool operator==(const Point & p) const { return x == p.x && y == p.y; }
};

std::string to_string(const Point & p)          // found by ADL
{
    return "<" + std::to_string(p.x) + "," + std::to_string(p.y) + ">";
}

namespace std
{
    template <>
    struct hash< Point >
    {
        size_t operator()(const Point & p) const
        {
            return std::hash< int >{}(p.x) * 31 + std::hash< int >{}(p.y);
        }
    };
}

static void test_to_string()
{
    // the test cases from the project description
    CHECK_EQ(std::to_string(42), "42");
    CHECK_EQ(std::to_string(3.14), "3.140000");
    CHECK_EQ(std::to_string('a'), "a");
    CHECK_EQ(std::to_string(true), "true");
    CHECK_EQ(std::to_string((unsigned int)(-1)), "4294967295");
    CHECK_EQ(std::to_string("hello world"), "hello world");
    CHECK_EQ(std::to_string(std::string("hello")), "hello");
    CHECK_EQ(std::to_string(std::make_pair(42, 43)), "(42, 43)");
    CHECK_EQ(std::to_string(std::make_pair(42, 3.14)), "(42, 3.140000)");
    CHECK_EQ(std::to_string(std::make_pair(42, 'a')), "(42, a)");
    CHECK_EQ(std::to_string(std::make_pair(42, true)), "(42, true)");
    CHECK_EQ(std::to_string(std::make_pair(-1, (unsigned int)(-1))), "(-1, 4294967295)");
    CHECK_EQ(std::to_string(std::make_pair(std::make_pair(42, 43), 44)), "((42, 43), 44)");
    CHECK_EQ(std::to_string(std::make_pair(42, std::make_pair(43, 44))), "(42, (43, 44))");
    CHECK_EQ(std::to_string(std::vector< int >{2, 3, 5}), "[2, 3, 5]");
    CHECK_EQ(std::to_string(std::vector< double >{1.2, 3.4, 5.6}),
             "[1.200000, 3.400000, 5.600000]");
    CHECK_EQ(std::to_string(std::vector< char >{'a', 'b', 'c'}), "[a, b, c]");
    CHECK_EQ(std::to_string(std::vector< std::string >{"ab", "cd", "ef"}), "[ab, cd, ef]");
    CHECK_EQ(std::to_string(std::vector< int >{}), "[]");
    CHECK_EQ(std::to_string(std::pair< int, int >{42, 43}), "(42, 43)");
    CHECK_EQ(std::to_string(std::unordered_map< int, int >{{42, 1}, {43, 2}, {44, 3}}),
             "{42:1, 43:2, 44:3}");
    CHECK_EQ(std::to_string(std::unordered_map< std::pair< int, int >, int >{
                 {{42, 1}, 2}, {{43, 2}, 3}, {{44, 3}, 4}}),
             "{(42, 1):2, (43, 2):3, (44, 3):4}");
    CHECK_EQ(std::to_string(std::unordered_map< int, int >{{1, 2}, {3, 4}}), "{1:2, 3:4}");
    CHECK_EQ(std::to_string(std::unordered_set< int >{1, 2, 3}), "{1, 2, 3}");
    CHECK_EQ(std::to_string(std::unordered_set< int >{}), "{}");

    // deeper mixtures
    CHECK_EQ(std::to_string(std::vector< std::pair< int, int > >{{1, 2}, {3, 4}}),
             "[(1, 2), (3, 4)]");
    CHECK_EQ(std::to_string(std::make_pair(std::vector< int >{1},
                                           std::unordered_set< std::string >{"x"})),
             "([1], {x})");
    CHECK_EQ(std::to_string(std::vector< std::vector< int > >{{1}, {}, {2, 3}}),
             "[[1], [], [2, 3]]");
    CHECK_EQ(std::to_string(std::make_tuple(1, "x", 'c')), "(1, x, c)");
    CHECK_EQ(std::to_string(std::list< int >{1, 2}), "[1, 2]");
    CHECK_EQ(std::to_string(std::deque< int >{3, 4}), "[3, 4]");
    CHECK_EQ(std::to_string(std::set< int >{3, 1, 2}), "{1, 2, 3}");
    CHECK_EQ(std::to_string(std::map< std::string, int >{{"b", 2}, {"a", 1}}), "{a:1, b:2}");
    CHECK_EQ(std::to_string(std::unordered_set< std::unordered_set< int > >{{2, 1}, {3}, {}}),
             "{{}, {3}, {1, 2}}");
    CHECK_EQ(std::to_string(std::unordered_map< std::string, std::vector< int > >{
                 {"q1", {1}}, {"q0", {}}}),
             "{q0:[], q1:[1]}");

    // user-defined element type (to_string found by ADL)
    CHECK_EQ(std::to_string(std::vector< Point >{{1, 2}, {3, 4}}), "[<1,2>, <3,4>]");
    CHECK_EQ(std::to_string(std::unordered_set< Point >{{1, 2}}), "{<1,2>}");

    // operator<<
    std::ostringstream out;
    out << std::vector< int >{1, 2} << " " << std::make_pair('a', 1) << " "
        << std::unordered_set< int >{5} << " " << std::unordered_map< int, char >{{1, 'z'}};
    CHECK_EQ(out.str(), "[1, 2] (a, 1) {5} {1:z}");
}

static void test_ordering()
{
    std::unordered_set< std::string > Q{"q0", "q1", "q2", "q100"};
    CHECK_EQ(std::to_string(Q), "{q0, q1, q100, q2}");        // canonical
    auto less = [](const auto & lhs, const auto & rhs)
    {
        return std::stoi(lhs.substr(1)) < std::stoi(rhs.substr(1));
    };
    CHECK_EQ(std::to_string(Q, less), "{q0, q1, q2, q100}");   // ordered by less

    // the professor's LESS struct (non-const operator())
    struct LESS
    {
        bool operator()(const std::string & lhs, const std::string & rhs)
        {
            return stoi(lhs.substr(1)) < stoi(rhs.substr(1));
        }
    };
    CHECK_EQ(std::to_string(Q, LESS()), "{q0, q1, q2, q100}");
    CHECK_EQ(std::to_string(std::set< int >{1, 2, 3}, std::greater< int >()), "{3, 2, 1}");
    CHECK_EQ(std::to_string(std::unordered_map< std::string, int >{{"q10", 1}, {"q9", 2}}, less),
             "{q9:2, q10:1}");
}

static void test_hash()
{
    // equal unordered sets built in different orders / bucket layouts
    std::unordered_set< int > a{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, b;
    b.rehash(1000);
    for (int i = 10; i >= 1; --i) b.insert(i);
    CHECK(a == b);
    CHECK_EQ(std::hash< std::unordered_set< int > >{}(a),
             std::hash< std::unordered_set< int > >{}(b));
    CHECK_EQ(std::to_string(a), std::to_string(b));

    typedef std::unordered_set< std::unordered_set< int > > SS;
    SS X{{1, 2}, {2, 3}}, Y{{3, 2}, {2, 1}};
    CHECK(X == Y);
    CHECK_EQ(std::hash< SS >{}(X), std::hash< SS >{}(Y));
    CHECK_EQ(std::to_string(X), std::to_string(Y));

    // sets of sets as keys of an unordered_map
    std::unordered_map< SS, int > m;
    m[X] = 1;
    m[Y] += 1;
    CHECK_EQ(m.size(), 1u);
    CHECK_EQ(m[X], 2);

    // hashes of other containers
    std::unordered_set< std::vector< int > > vs{{1, 2}, {2, 1}, {1, 2}};
    CHECK_EQ(vs.size(), 2u);
    std::unordered_set< std::pair< std::string, std::vector< char > > > ps{
        {"a", {'x'}}, {"a", {'x'}}, {"a", {'y'}}};
    CHECK_EQ(ps.size(), 2u);
    std::unordered_set< std::tuple< int, char, std::string > > ts{{1, 'a', "x"}, {1, 'a', "x"}};
    CHECK_EQ(ts.size(), 1u);
    std::unordered_set< std::unordered_map< int, int > > ms{{{1, 2}, {3, 4}}, {{3, 4}, {1, 2}}};
    CHECK_EQ(ms.size(), 1u);
    std::unordered_set< std::set< int > > os{{1, 2}, {2, 1}};
    CHECK_EQ(os.size(), 1u);
    std::unordered_set< std::list< int > > ls{{1, 2}, {2, 1}};
    CHECK_EQ(ls.size(), 2u);
    CHECK(std::hash< std::pair< int, int > >{}({1, 2})
          != std::hash< std::pair< int, int > >{}({2, 1}));
}

static void test_set_operations()
{
    std::unordered_set< int > X{1, 2, 3}, Y{2, 3, 4};
    CHECK(is_member(1, X));
    CHECK(!is_member(4, X));
    CHECK(has(Y, 4));
    CHECK(is_member(2, std::vector< int >{1, 2}));
    CHECK((X | Y) == (std::unordered_set< int >{1, 2, 3, 4}));
    CHECK((X & Y) == (std::unordered_set< int >{2, 3}));
    CHECK((X - Y) == (std::unordered_set< int >{1}));
    CHECK((X ^ Y) == (std::unordered_set< int >{1, 4}));
    std::unordered_set< int > Z = X;
    Z |= Y;  CHECK_EQ(Z.size(), 4u);
    Z &= X;  CHECK(Z == X);
    Z -= Y;  CHECK(Z == (std::unordered_set< int >{1}));
    CHECK(is_subset(std::unordered_set< int >{2}, X));
    CHECK(!is_subset(Y, X));
    CHECK(is_subset(std::unordered_set< int >{}, X));

    std::set< int > A{1, 2, 3}, B{3, 4};
    CHECK((A | B) == (std::set< int >{1, 2, 3, 4}));
    CHECK((A & B) == (std::set< int >{3}));
    CHECK((A - B) == (std::set< int >{1, 2}));
    CHECK((A ^ B) == (std::set< int >{1, 2, 4}));

    auto C = crossprod(A, B);
    CHECK_EQ(C.size(), 6u);
    CHECK(is_member(std::make_pair(2, 4), C));
    CHECK_EQ(std::to_string(A * std::set< char >{'x'}), "{(1, x), (2, x), (3, x)}");
    auto UC = X * std::unordered_set< std::string >{"a", "b"};
    CHECK_EQ(UC.size(), 6u);
    CHECK(is_member(std::make_pair(3, std::string("b")), UC));

    auto P = powset(X);
    CHECK_EQ(P.size(), 8u);
    CHECK(is_member(std::unordered_set< int >{}, P));
    CHECK(is_member(std::unordered_set< int >{1, 3}, P));
    CHECK_EQ(std::to_string(powset(std::set< int >{1, 2})), "{{}, {1}, {1, 2}, {2}}");
    CHECK_EQ(std::to_string(powset(std::unordered_set< char >{'a', 'b'})),
             "{{}, {a}, {b}, {a, b}}");
}

int main(int, char * argv[])
{
    test_to_string();
    test_ordering();
    test_hash();
    test_set_operations();
    return test::report(argv[0]);
}
