#include "shorthand.h"
#include "grammar.h"
#include "model.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

namespace core
{
namespace
{
    typedef std::string Str;
    typedef std::vector< Str > Word;
    typedef std::set< char > Chars;

    const int FIRST = 32, LAST = 126;           // the printable ASCII characters

    const ::Pattern::Sigma_type & alphabet()
    {
        static const ::Pattern::Sigma_type S = []
        {
            ::Pattern::Sigma_type s;
            for (int c = FIRST; c <= LAST; ++c) s.insert(char(c));
            return s;
        }();
        return S;
    }

    Str symbol(char c) { return c == ' ' ? SPACE : Str(1, c); }
    char character(const Str & a) { return a == SPACE ? ' ' : a[0]; }

    ::Pattern read(const Str & text)
    {
        for (const Str & c : code_points(text))
            if (c.size() > 1)
                throw std::invalid_argument("Shorthand only knows ASCII characters, and " + c + " is not one.");
        const ::Pattern p(text);
        if (p.has_backreferences())
            throw std::invalid_argument("\\1 stands for the text that a group has matched. No finite automaton "
                                        "can remember that, so this expression is not regular.");
        p.to_NFA({});                           // throws if the rest cannot be converted
        return p;
    }

    Rx with_strings(const ::Regex< char > & r)
    {
        typedef ::Regex< char >::Kind Kind;
        switch (r.kind())
        {
            case Kind::EMPTY:   return Rx::empty();
            case Kind::EPSILON: return Rx::epsilon();
            case Kind::SYMBOL:  return Rx::symbol(symbol(r.sym()));
            case Kind::STAR:    return with_strings(r.children()[0]).star();
            default: break;
        }
        const bool all = r.kind() == Kind::CONCAT;
        Word symbols;
        std::vector< Rx > parts;
        for (const ::Regex< char > & c : r.children())
            if (!all && c.kind() == Kind::SYMBOL) symbols.push_back(symbol(c.sym()));
            else parts.push_back(with_strings(c));
        if (!symbols.empty()) parts.push_back(Rx::any_of(symbols));
        // joined in pairs, since every join copies both parts
        for (std::size_t step = 1; step < parts.size(); step *= 2)
            for (std::size_t i = 0; i + step < parts.size(); i += 2 * step)
                parts[i] = all ? parts[i] + parts[i + step] : parts[i] | parts[i + step];
        return parts[0];
    }

    //-------------------------------------------------------------------------
    // Regex -> shorthand
    //-------------------------------------------------------------------------
    template < typename Test > Chars chars(Test test)
    {
        Chars s;
        for (int c = FIRST; c <= LAST; ++c) if (test(c)) s.insert(char(c));
        return s;
    }

    Chars minus(const Chars & a, const Chars & b)
    {
        return chars([&](int c) { return a.count(char(c)) && !b.count(char(c)); });
    }

    // What to write between [ and ].
    Str members(Chars s)
    {
        static const Chars word = chars([](int c) { return c == '_' || std::isalnum(c); });
        Str out;
        if (s.erase('-')) out += "-";
        if (std::includes(s.begin(), s.end(), word.begin(), word.end())) { out += "\\w"; s = minus(s, word); }
        const bool space = s.erase(' ');
        for (auto it = s.begin(); it != s.end();)
        {
            const char first = *it;
            char last = first;
            // a range stays inside 0-9, A-Z or a-z
            while (++it != s.end() && *it == last + 1 && std::isalnum(*it) && std::isalnum(first)) last = *it;
            if (Str("\\]^[").find(first) != Str::npos) out += "\\";
            out += first;
            if (last > first + 1) out += "-";
            if (last > first) out += last;
        }
        return out + (space ? "\\s" : "");
    }

    Str one_of(const Chars & s)
    {
        static const std::map< Chars, Str > names = []
        {
            const Chars all = chars([](int) { return true; });
            const Chars digit = chars([](int c) { return std::isdigit(c); });
            const Chars word = chars([](int c) { return c == '_' || std::isalnum(c); });
            const Chars space{' '};
            return std::map< Chars, Str >{{all, "."}, {digit, "\\d"}, {word, "\\w"}, {space, "\\s"},
                                          {minus(all, digit), "\\D"}, {minus(all, word), "\\W"},
                                          {minus(all, space), "\\S"}};
        }();
        const auto it = names.find(s);
        if (it != names.end()) return it->second;
        if (s.size() == 1)
            return (Str("\\^$.|?*+()[]{}").find(*s.begin()) != Str::npos ? "\\" : "") + Str(1, *s.begin());
        const Str in = "[" + members(s) + "]", out = "[^" + members(chars([&](int c) { return !s.count(char(c)); })) + "]";
        return in.size() <= out.size() ? in : out;
    }

    enum Level { ALTERNATIVES, SEQUENCE, REPEATED, ATOM };      // how tightly the text binds
    struct Text { Str s; Level level; };

    Text write(const Rx & r);

    Str write(const Rx & r, Level least)
    {
        const Text t = write(r);
        return t.level < least ? "(" + t.s + ")" : t.s;
    }

    // Is r = (ε|x) or, nested, (ε|x(ε|x(...)))?  Returns how many x there are.
    int optional_copies(const Rx & r, const Rx & x)
    {
        if (r.kind() != Rx::Kind::UNION || r.children()[0].kind() != Rx::Kind::EPSILON) return 0;
        Rx rest;
        for (const Rx & c : r.children()) if (c.kind() != Rx::Kind::EPSILON) rest |= c;
        if (rest == x) return 1;
        if (rest.kind() != Rx::Kind::CONCAT || rest.children().size() != 2 || rest.children()[0] != x) return 0;
        const int n = optional_copies(rest.children()[1], x);
        return n > 0 ? n + 1 : 0;
    }

    Text sequence(const Rx & r)
    {
        const std::vector< Rx > kids = r.children();
        std::vector< Text > parts;
        for (std::size_t i = 0; i < kids.size();)
        {
            const Rx & x = kids[i];
            std::size_t n = 1;                                  // n copies of x
            while (i + n < kids.size() && kids[i + n] == x) ++n;
            i += n;
            const Str one = write(x, ATOM), count = std::to_string(n);
            const int more = i < kids.size() ? optional_copies(kids[i], x) : 0;
            if (i < kids.size() && kids[i].kind() == Rx::Kind::STAR && kids[i].children()[0] == x)
            {
                parts.push_back({one + (n == 1 ? "+" : "{" + count + ",}"), REPEATED});
                ++i;
            }
            else if (more > 0)
            {
                parts.push_back({one + "{" + count + "," + std::to_string(n + more) + "}", REPEATED});
                ++i;
            }
            else if (n > 1 && n * one.size() > one.size() + count.size() + 2)
                parts.push_back({one + "{" + count + "}", REPEATED});
            else
                for (std::size_t k = 0; k < n; ++k) parts.push_back({write(x, SEQUENCE), SEQUENCE});
        }
        if (parts.size() == 1) return parts[0];
        Str s;
        for (const Text & t : parts) s += t.s;
        return {s, SEQUENCE};
    }

    Text write(const Rx & r)
    {
        switch (r.kind())
        {
            case Rx::Kind::EMPTY:   return {EMPTY_SET, ATOM};
            case Rx::Kind::EPSILON: return {EPSILON, ATOM};
            case Rx::Kind::SYMBOL:  return {one_of({character(r.sym())}), ATOM};
            case Rx::Kind::STAR:    return {write(r.children()[0], ATOM) + "*", REPEATED};
            case Rx::Kind::CONCAT:  return sequence(r);
            case Rx::Kind::UNION:   break;
        }
        Chars set;
        Str s;
        int parts = 0;
        bool empty = false;
        Level level = ATOM;
        for (const Rx & c : r.children())
            if (c.kind() == Rx::Kind::EPSILON) empty = true;
            else if (c.kind() == Rx::Kind::SYMBOL) set.insert(character(c.sym()));
            else
            {
                const Text t = write(c);
                s += (parts++ > 0 ? "|" : "") + t.s;
                level = t.level;
            }
        if (!set.empty())
        {
            s = one_of(set) + (parts++ > 0 ? "|" : "") + s;
            if (parts == 1) level = ATOM;
        }
        if (parts > 1) level = ALTERNATIVES;
        if (!empty) return {s, level};
        return {(level == ATOM ? s : "(" + s + ")") + "?", REPEATED};
    }
}

std::optional< Rx > shorthand_regex(const Str & text)
{
    const ::Pattern p = read(text);
    ::Regex< char > r;
    try { r = p.to_regex(alphabet()); }
    catch (const std::invalid_argument &) { return std::nullopt; }
    if (r.size() > 50000)
        throw std::invalid_argument("Written out, this expression has " + std::to_string(r.size())
                                    + " parts, which is too many. Try smaller numbers in { }.");
    return with_strings(r);
}

::NFA< Str, int > shorthand_nfa(const Str & text)
{
    typedef ::NFA< Str, int > Result;
    const auto N = read(text).to_NFA(alphabet());
    Result::Delta_type delta;
    std::unordered_set< Str > Sigma;
    for (const auto & kv : N.delta())
    {
        const Str a = symbol(kv.first.second);
        if (kv.second.empty()) continue;
        Sigma.insert(a);
        delta[{kv.first.first, a}] = kv.second;
    }
    return Result(Sigma, N.Q(), N.q0(), N.F(), delta, N.epsilon());
}

Str shorthand_text(const Rx & r) { return write(r).s; }

Str class_text(const std::vector< Str > & symbols)
{
    Chars s;
    for (const Str & a : symbols) s.insert(character(a));
    return one_of(s);
}

std::vector< Str > shorthand_word(const Str & input)
{
    Word w;
    for (const Str & c : code_points(input))
    {
        const Str a = c == " " ? SPACE : c;
        if (a != SPACE && (a.size() > 1 || !alphabet().count(a[0])))
            throw std::invalid_argument("With shorthand, the input can only have printable ASCII characters and spaces.");
        w.push_back(a);
    }
    return w;
}

bool looks_like_shorthand(const Str & text)
{
    static const ::Pattern signs(R"(\\[dDwWsSbB]|(?<!\\)(\[[^\]]+\]|\{\d+,?\d*\}|\{,\d+\}|\(\?|\$$)|^\^)");
    return signs.search(text).has_value();
}
}
