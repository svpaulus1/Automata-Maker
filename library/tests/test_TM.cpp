// Tests for TM.h
#include "test.h"

typedef TM< char, std::string > M_t;

// HMU Example 8.2: {0^n 1^n : n >= 1}
static M_t zeros_ones()
{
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
    return M_t({'0', '1'}, {'0', '1', 'X', 'Y', 'B'},
               {"q0", "q1", "q2", "q3", "q4"}, "q0", 'B', {"q4"}, d);
}

// binary increment: move to the right end, then add 1 with carry
static M_t increment()
{
    M_t::Delta_type d;
    d[{"right", '0'}] = {"right", '0', M_t::R};
    d[{"right", '1'}] = {"right", '1', M_t::R};
    d[{"right", 'B'}] = {"carry", 'B', M_t::L};
    d[{"carry", '1'}] = {"carry", '0', M_t::L};
    d[{"carry", '0'}] = {"done", '1', M_t::L};
    d[{"carry", 'B'}] = {"done", '1', M_t::L};
    return M_t({'0', '1'}, {'0', '1', 'B'}, {"right", "carry", "done"},
               "right", 'B', {"done"}, d);
}

static void test_zeros_ones()
{
    M_t M = zeros_ones();
    for (const auto & w : test::all_words< char >({'0', '1'}, 10))
    {
        std::size_t n = w.size() / 2;
        bool expected = !w.empty() && w.size() % 2 == 0;
        for (std::size_t i = 0; i < w.size(); ++i)
            expected = expected && w[i] == (i < n ? '0' : '1');
        CHECK_EQ(M(w), expected);
    }

    // the computation of HMU Example 8.2 on 0011
    std::string ids;
    for (const auto & id : M.IDs(std::string("0011"))) ids += M_t::ID_str(id) + "\n";
    CHECK_EQ(ids,
             "q0 0 0 1 1\n"
             "X q1 0 1 1\n"
             "X 0 q1 1 1\n"
             "X q2 0 Y 1\n"
             "q2 X 0 Y 1\n"
             "X q0 0 Y 1\n"
             "X X q1 Y 1\n"
             "X X Y q1 1\n"
             "X X q2 Y Y\n"
             "X q2 X Y Y\n"
             "X X q0 Y Y\n"
             "X X Y q3 Y\n"
             "X X Y Y q3 B\n"
             "X X Y Y B q4 B\n");
    CHECK_EQ(std::to_string(M.IDs(std::string("01")).front()), "([], q0, [0, 1])");
    CHECK_EQ(M.run(std::string("0010")), M_t::REJECT);
    CHECK_THROWS(M(std::string("0a")), std::invalid_argument);
}

static void test_increment()
{
    M_t M = increment();
    auto out = [&](const std::string & w)
    {
        auto v = M.output(w);
        return std::string(v.begin(), v.end());
    };
    CHECK_EQ(out("0"), "1");
    CHECK_EQ(out("1011"), "1100");
    CHECK_EQ(out("111"), "1000");
    CHECK_EQ(out(""), "1");
    for (int n = 0; n < 64; ++n)
    {
        std::string s;
        for (int x = n; x > 0; x /= 2) s = char('0' + x % 2) + s;
        if (s.empty()) s = "0";
        std::string t;
        for (int x = n + 1; x > 0; x /= 2) t = char('0' + x % 2) + t;
        CHECK_EQ(out(s), t);
    }
}

static void test_loop_and_validation()
{
    M_t::Delta_type d;
    d[{"s", 'B'}] = {"s", 'B', M_t::R};
    d[{"s", 'a'}] = {"s", 'a', M_t::R};
    M_t M({'a'}, {'a', 'B'}, {"s", "t"}, "s", 'B', {"t"}, d);
    CHECK_EQ(M.run(std::string("a"), 1000), M_t::TIMEOUT);
    CHECK_THROWS(M.accepts(std::string("a"), 1000), std::runtime_error);
    CHECK_EQ(M.IDs(std::string("a"), 5).size(), 6u);

    CHECK_THROWS(M_t({'a'}, {'a'}, {"s"}, "s", 'B', {}, {}), std::invalid_argument);
    CHECK_THROWS(M_t({'a'}, {'a', 'B'}, {"s"}, "x", 'B', {}, {}), std::invalid_argument);
    CHECK_THROWS(M_t({'a', 'B'}, {'a', 'B'}, {"s"}, "s", 'B', {}, {}), std::invalid_argument);
    CHECK(M.str().find("delta(s, a) = (s, a, R)") != std::string::npos);
}

int main(int, char * argv[])
{
    test_zeros_ones();
    test_increment();
    test_loop_and_validation();
    return test::report(argv[0]);
}
