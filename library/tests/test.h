//=============================================================================
// test.h -- a minimal test harness (no external dependencies)
//=============================================================================
#ifndef TEST_H
#define TEST_H

#include "automata.h"

#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace test
{
    inline int & checks()   { static int n = 0; return n; }
    inline int & failures() { static int n = 0; return n; }

    inline void fail(const char * file, int line, const std::string & msg)
    {
        ++failures();
        std::cerr << file << ":" << line << ": FAILED: " << msg << "\n";
    }

    inline int report(const char * name)
    {
        std::cout << name << ": " << (checks() - failures()) << "/" << checks()
                  << " checks passed" << (failures() ? "  <-- FAILURES" : "")
                  << "\n";
        return failures() ? 1 : 0;
    }

    // all words over the alphabet of length <= n, in shortlex order
    template < typename S >
    std::vector< std::vector< S > > all_words(const std::vector< S > & alphabet,
                                              std::size_t n)
    {
        std::vector< std::vector< S > > ret{{}};
        std::size_t begin = 0;
        for (std::size_t len = 1; len <= n; ++len)
        {
            std::size_t end = ret.size();
            for (std::size_t i = begin; i < end; ++i)
                for (const S & a : alphabet)
                {
                    std::vector< S > w = ret[i];
                    w.push_back(a);
                    ret.push_back(w);
                }
            begin = end;
        }
        return ret;
    }

    inline std::string word_str(const std::vector< char > & w)
    {
        return std::string(w.begin(), w.end());
    }
}

#define CHECK(...)                                                           \
    do {                                                                     \
        ++test::checks();                                                    \
        if (!(__VA_ARGS__)) test::fail(__FILE__, __LINE__, #__VA_ARGS__);    \
    } while (0)

#define CHECK_EQ(a, b)                                                       \
    do {                                                                     \
        ++test::checks();                                                    \
        const auto & _a = (a);                                               \
        const auto & _b = (b);                                               \
        if (!(_a == _b))                                                     \
            test::fail(__FILE__, __LINE__,                                   \
                       std::string(#a " == " #b "\n    left:  ")             \
                       + automata_detail::str(_a) + "\n    right: "          \
                       + automata_detail::str(_b));                          \
    } while (0)

#define CHECK_THROWS(expr, E)                                                \
    do {                                                                     \
        ++test::checks();                                                    \
        bool _thrown = false;                                                \
        try { (void)(expr); } catch (const E &) { _thrown = true; }          \
        if (!_thrown)                                                        \
            test::fail(__FILE__, __LINE__, #expr " did not throw " #E);      \
    } while (0)

#endif
