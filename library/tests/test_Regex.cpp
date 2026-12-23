// Tests for Regex.h
#include "test.h"

#include <regex>

typedef Regex< char > R;

// random regular expression over {a, b, c}
static R random_regex(std::mt19937 & rng, int depth)
{
    int choice = (depth == 0) ? int(rng() % 5) : int(rng() % 9);
    switch (choice)
    {
        case 0: return R::symbol('a');
        case 1: return R::symbol('b');
        case 2: return R::symbol('c');
        case 3: return R::epsilon();
        case 4: return (rng() % 4 == 0) ? R::empty() : R::symbol('a');
        case 5: case 6: return random_regex(rng, depth - 1) | random_regex(rng, depth - 1);
        case 7: return random_regex(rng, depth - 1) + random_regex(rng, depth - 1);
        default: return random_regex(rng, depth - 1).star();
    }
}

// translate to ECMAScript syntax for std::regex (an independent oracle)
static std::string ecma(const R & r)
{
    switch (r.kind())
    {
        case R::Kind::EMPTY:   return "(?!)";
        case R::Kind::EPSILON: return "(?:)";
        case R::Kind::SYMBOL:  return std::string(1, r.sym());
        case R::Kind::STAR:    return "(?:" + ecma(r.children()[0]) + ")*";
        case R::Kind::CONCAT:
        {
            std::string s;
            for (const R & k : r.children()) s += "(?:" + ecma(k) + ")";
            return s;
        }
        case R::Kind::UNION:
        {
            std::string s;
            for (const R & k : r.children()) s += (s.empty() ? "(?:" : "|(?:") + ecma(k) + ")";
            return s;
        }
    }
    return "";
}

static void test_parse_print()
{
    CHECK_EQ(R::parse("(a|b)*abb").str(), "(a|b)*abb");
    CHECK_EQ(R::parse("ab|c*").str(), "c*|ab");                // canonical order
    CHECK_EQ(R::parse("a(b|c)").str(), "a(b|c)");
    CHECK_EQ(R::parse("(ab)*").str(), "(ab)*");
    CHECK_EQ(R::parse("a b  c").str(), "abc");                 // blanks ignored
    CHECK_EQ(R::parse("a+").str(), "aa*");
    CHECK_EQ(R::parse("a?").str(), "ε|a");
    CHECK_EQ(R::parse("()").str(), "ε");
    CHECK_EQ(R::parse("").str(), "ε");
    CHECK_EQ(R::parse("ε|a").str(), "ε|a");
    CHECK_EQ(R::parse("∅").str(), "∅");
    CHECK_EQ(R::parse("\\*\\(").str(), "\\*\\(");              // escaped meta characters
    CHECK(R::parse("\\*")(std::string("*")));

    // simplifications
    CHECK_EQ(R::parse("a|a").str(), "a");
    CHECK_EQ(R::parse("∅|a").str(), "a");
    CHECK_EQ(R::parse("∅a").str(), "∅");
    CHECK_EQ(R::parse("εa").str(), "a");
    CHECK_EQ(R::parse("a**").str(), "a*");
    CHECK_EQ(R::parse("(ε|a)*").str(), "a*");
    CHECK_EQ(R::parse("ε|aa*").str(), "a*");
    CHECK_EQ(R::parse("a|a*").str(), "a*");
    CHECK_EQ(R::parse("a*a*").str(), "a*");
    CHECK_EQ(R::parse("∅*").str(), "ε");
    CHECK(R::parse("b|a") == R::parse("a|b"));
    CHECK(R::parse("(a|b)|c") == R::parse("a|(b|c)"));
    CHECK(R::parse("a(bc)") == R::parse("(ab)c"));
    CHECK(R::parse("ab") != R::parse("ba"));

    // building with operators
    R a = R::symbol('a'), b = R::symbol('b');
    CHECK_EQ(((a | b).star() + a).str(), "(a|b)*a");
    CHECK_EQ(a.plus().str(), "aa*");
    CHECK_EQ(a.optional().str(), "ε|a");
    CHECK_EQ(R::any_of({'c', 'a', 'b'}).str(), "a|b|c");

    // errors
    CHECK_THROWS(R::parse("(a"), std::invalid_argument);
    CHECK_THROWS(R::parse("a)"), std::invalid_argument);
    CHECK_THROWS(R::parse("*a"), std::invalid_argument);
    CHECK_THROWS(R::parse("<ab>"), std::invalid_argument);     // not a char

    // round trip of random expressions
    std::mt19937 rng(5);
    for (int i = 0; i < 300; ++i)
    {
        R r = random_regex(rng, 4);
        CHECK(R::parse(r.str()) == r);
    }
}

static void test_acceptance()
{
    R r = R::parse("(a|b)*abb");
    CHECK(r(std::string("abb")));
    CHECK(r(std::string("babb")));
    CHECK(!r(std::string("abab")));
    CHECK(!r(std::string("")));
    CHECK(!r(std::string("abbc")));
    CHECK(r({'a', 'a', 'b', 'b'}));
    CHECK_EQ(r.derivative('a').str(), "bb|(a|b)*abb");
    CHECK(R::parse("a*").nullable());
    CHECK(!R::parse("a*b").nullable());

    // derivatives vs Thompson NFA vs subset construction vs std::regex
    std::mt19937 rng(42);
    const std::vector< char > alphabet{'a', 'b', 'c'};
    const auto words = test::all_words< char >(alphabet, 5);
    for (int i = 0; i < 300; ++i)
    {
        R x = random_regex(rng, 4);
        std::unordered_set< char > Sigma(alphabet.begin(), alphabet.end());
        auto N = x.to_NFA(Sigma);
        auto D = N.to_DFA().minimize();
        std::regex oracle(ecma(x));
        for (const auto & w : words)
        {
            bool expected = std::regex_match(test::word_str(w), oracle);
            CHECK_EQ(x(w), expected);
            CHECK_EQ(N(w), expected);
            CHECK_EQ(D(w), expected);
        }
        // regex -> NFA -> DFA -> NFA -> regex gives an equivalent expression
        R y = D.to_NFA().to_regex();
        CHECK(y.to_NFA(Sigma).to_DFA().equivalent(D));
    }

    // long words
    std::string w(5000, 'a');
    w += "abb";
    CHECK(r(w));
    CHECK(!r(w + "a"));
}

static void test_thompson()
{
    auto N = R::parse("a|b").to_NFA();
    CHECK_EQ(N.size(), 6u);
    CHECK(N.Sigma() == (std::unordered_set< char >{'a', 'b'}));
    CHECK_EQ(R::parse("(a|b)*abb").to_NFA().to_DFA().minimize().size(), 4u);
    CHECK_THROWS(R::parse("abc").to_NFA({'a', 'b'}), std::invalid_argument);
    auto E = R::empty().to_NFA({'a'});
    CHECK(!E(std::string("")));
    CHECK(!E(std::string("a")));
}

static void test_other_symbol_types()
{
    // multi-character symbols
    typedef Regex< std::string > RS;
    RS r = RS::parse("<if>(<x>|<y>)*<fi>");
    CHECK_EQ(r.str(), "<if>(x|y)*<fi>");          // 1-char symbols print bare
    CHECK(r(std::vector< std::string >{"if", "x", "y", "fi"}));
    CHECK(!r(std::vector< std::string >{"if", "x"}));
    CHECK(RS::parse("ab")(std::vector< std::string >{"a", "b"}));
    CHECK_EQ(RS::symbol("x").str(), "x");

    // integer symbols with a custom symbol parser
    typedef Regex< int > RI;
    RI ri = RI::parse("<10>(<20>|<30>)*", [](const std::string & s) { return std::stoi(s); });
    CHECK(ri(std::vector< int >{10, 30, 20}));
    CHECK(!ri(std::vector< int >{20}));
    CHECK_EQ(ri.str(), "<10>(<20>|<30>)*");
    auto N = ri.to_NFA();
    CHECK(N(std::vector< int >{10, 20, 20}));
    CHECK(ri.symbols() == (std::unordered_set< int >{10, 20, 30}));

    // pairs as symbols
    typedef std::pair< int, int > P;
    Regex< P > rp = Regex< P >::symbol({1, 2}).star();
    CHECK(rp(std::vector< P >{{1, 2}, {1, 2}}));
    CHECK(!rp(std::vector< P >{{2, 1}}));
    CHECK_EQ(rp.str(), "<(1, 2)>*");
}

int main(int, char * argv[])
{
    test_parse_print();
    test_acceptance();
    test_thompson();
    test_other_symbol_types();
    return test::report(argv[0]);
}
