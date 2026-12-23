//=============================================================================
// Regex.h
//
// Regular expressions over an arbitrary symbol type:
//
//     r ::= ∅ | ε | a | r | r  (union) | r r (concatenation) | r*
//
// Building expressions:
//     typedef Regex< char > R;
//     R r = (R::symbol('a') | R::symbol('b')).star() + R::symbol('a');
//     R s = R::parse("(a|b)*a");          // for Regex<char>, Regex<std::string>
//
// Operators:  r | s  (union),  r + s  (concatenation),  r.star(),
//             r.plus() = r r*,  r.optional() = ε | r
//
// Expressions are kept in a simplified canonical form (unions are flattened,
// sorted and without duplicates; ∅ and ε are absorbed; r** = r*; ...), so
// two expressions that differ only by these identities compare equal.
//
// Acceptance r(w) uses Brzozowski derivatives:  w = a1...an is in L(r) iff
// the derivative d_an(...d_a1(r)) is nullable.
//
// Text syntax (Regex::parse / str()):
//     |          union                     *  +  ?   postfix operators
//     ( )        grouping, () is ε         ε  ∅      (UTF-8) epsilon, empty set
//     \c         the character c as a symbol (for meta characters)
//     <text>     a symbol whose text has several characters
//     whitespace is ignored (use "\ " for a space symbol)
//=============================================================================
#ifndef REGEX_H
#define REGEX_H

#include "STL_util.h"

#include <cctype>
#include <initializer_list>
#include <memory>
#include <optional>

template < typename Symbol, typename State > class NFA;

template < typename Symbol >
class Regex
{
public:
    enum class Kind { EMPTY, EPSILON, SYMBOL, STAR, CONCAT, UNION };

    //-------------------------------------------------------------------------
    // Construction
    //-------------------------------------------------------------------------
    Regex() : root_(empty_node()) {}            // ∅

    static Regex empty()   { return Regex(empty_node()); }
    static Regex epsilon() { return Regex(epsilon_node()); }
    static Regex symbol(const Symbol & a)
    {
        return Regex(make(Kind::SYMBOL, a, {}));
    }

    // Union of symbols / any regexes given as a list.
    static Regex any_of(const std::vector< Symbol > & syms)
    {
        std::vector< NodePtr > v;
        for (const Symbol & a : syms) v.push_back(make(Kind::SYMBOL, a, {}));
        return Regex(alt_(v));
    }

    // Parse the text syntax described above.  make_symbol converts the text
    // of a symbol to a Symbol.  The one-argument version works for
    // Regex<char> and Regex<std::string>.
    template < typename Func >
    static Regex parse(const std::string & text, Func make_symbol);
    static Regex parse(const std::string & text);

    Regex operator|(const Regex & r) const { return Regex(alt_({root_, r.root_})); }
    Regex operator+(const Regex & r) const { return Regex(cat_({root_, r.root_})); }
    Regex & operator|=(const Regex & r) { return *this = *this | r; }
    Regex & operator+=(const Regex & r) { return *this = *this + r; }
    Regex star() const { return Regex(star_(root_)); }
    Regex plus() const { return *this + star(); }
    Regex optional() const { return epsilon() | *this; }

    //-------------------------------------------------------------------------
    // Structure
    //-------------------------------------------------------------------------
    Kind kind() const { return root_->kind; }
    const Symbol & sym() const { return *root_->sym; }      // kind() == SYMBOL
    std::vector< Regex > children() const
    {
        std::vector< Regex > v;
        for (const auto & p : root_->kids) v.push_back(Regex(p));
        return v;
    }
    std::size_t size() const { return root_->size; }       // number of nodes
    std::unordered_set< Symbol > symbols() const;

    bool operator==(const Regex & r) const { return equal(root_.get(), r.root_.get()); }
    bool operator!=(const Regex & r) const { return !(*this == r); }
    std::size_t hash() const { return root_->hash; }

    //-------------------------------------------------------------------------
    // Acceptance
    //-------------------------------------------------------------------------
    bool nullable() const { return root_->nullable; }       // ε in L(r) ?
    Regex derivative(const Symbol & a) const { return Regex(deriv(root_, a)); }

    template < typename Word >
    bool accepts(const Word & w) const;

    template < typename Word >
    bool operator()(const Word & w) const { return accepts(w); }

    bool operator()(std::initializer_list< Symbol > w) const
    {
        return accepts(w);
    }

    //-------------------------------------------------------------------------
    // Conversion to NFA (Thompson's construction).  The alphabet is the set
    // of symbols in r, or Sigma (which must contain them).
    //-------------------------------------------------------------------------
    NFA< Symbol, int > to_NFA() const { return to_NFA(symbols()); }
    NFA< Symbol, int > to_NFA(const std::unordered_set< Symbol > & Sigma) const;

    std::string str() const { return to_str(root_.get(), 0); }

private:
    struct Node
    {
        Kind kind;
        std::optional< Symbol > sym;
        std::vector< std::shared_ptr< const Node > > kids;
        bool nullable;
        std::size_t hash;
        std::size_t size;
    };
    typedef std::shared_ptr< const Node > NodePtr;

    explicit Regex(NodePtr p) : root_(std::move(p)) {}

    static NodePtr make(Kind kind, std::optional< Symbol > sym,
                        std::vector< NodePtr > kids);
    static NodePtr empty_node();
    static NodePtr epsilon_node();
    static NodePtr alt_(std::vector< NodePtr > v);
    static NodePtr cat_(std::vector< NodePtr > v);
    static NodePtr star_(const NodePtr & p);
    static NodePtr deriv(const NodePtr & p, const Symbol & a);
    static int compare_symbols(const Symbol & a, const Symbol & b);
    static int compare(const Node * a, const Node * b);
    static bool equal(const Node * a, const Node * b);
    static std::string symbol_text(const Symbol & a);
    static std::string to_str(const Node * p, int prec);

    template < typename Func > struct Parser;

    NodePtr root_;
};

//=============================================================================
// Implementation
//=============================================================================
template < typename Symbol >
typename Regex< Symbol >::NodePtr
Regex< Symbol >::make(Kind kind, std::optional< Symbol > sym,
                      std::vector< NodePtr > kids)
{
    auto p = std::make_shared< Node >();
    p->kind = kind;
    p->sym = std::move(sym);
    p->kids = std::move(kids);
    p->size = 1;
    std::size_t h = std::hash< int >{}(static_cast< int >(kind)) + 0x51ed27;
    switch (kind)
    {
        case Kind::EMPTY:   p->nullable = false; break;
        case Kind::EPSILON: p->nullable = true;  break;
        case Kind::SYMBOL:
            p->nullable = false;
            stl_util_detail::hash_combine(h, std::hash< Symbol >{}(*p->sym));
            break;
        case Kind::STAR:    p->nullable = true;  break;
        case Kind::CONCAT:  p->nullable = true;  break;
        case Kind::UNION:   p->nullable = false; break;
    }
    for (const auto & k : p->kids)
    {
        if (kind == Kind::CONCAT) p->nullable = p->nullable && k->nullable;
        if (kind == Kind::UNION)  p->nullable = p->nullable || k->nullable;
        stl_util_detail::hash_combine(h, k->hash);
        p->size += k->size;
    }
    p->hash = h;
    return p;
}

template < typename Symbol >
typename Regex< Symbol >::NodePtr Regex< Symbol >::empty_node()
{
    static const NodePtr p = make(Kind::EMPTY, std::nullopt, {});
    return p;
}

template < typename Symbol >
typename Regex< Symbol >::NodePtr Regex< Symbol >::epsilon_node()
{
    static const NodePtr p = make(Kind::EPSILON, std::nullopt, {});
    return p;
}

template < typename Symbol >
int Regex< Symbol >::compare_symbols(const Symbol & a, const Symbol & b)
{
    if (a == b) return 0;
    if constexpr (stl_util_detail::orderable< Symbol >::value)
    {
        if (a < b) return -1;
        if (b < a) return 1;
    }
    std::string x = automata_detail::str(a), y = automata_detail::str(b);
    if (x != y) return stl_util_detail::shortlex_less(x, y) ? -1 : 1;
    std::size_t hx = std::hash< Symbol >{}(a), hy = std::hash< Symbol >{}(b);
    return hx < hy ? -1 : (hx > hy ? 1 : 0);
}

// A total order on (canonical) expressions: by kind, then by structure.
template < typename Symbol >
int Regex< Symbol >::compare(const Node * a, const Node * b)
{
    if (a == b) return 0;
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    if (a->kind == Kind::SYMBOL) return compare_symbols(*a->sym, *b->sym);
    std::size_t n = std::min(a->kids.size(), b->kids.size());
    for (std::size_t i = 0; i < n; ++i)
    {
        int c = compare(a->kids[i].get(), b->kids[i].get());
        if (c != 0) return c;
    }
    if (a->kids.size() != b->kids.size())
        return a->kids.size() < b->kids.size() ? -1 : 1;
    return 0;
}

template < typename Symbol >
bool Regex< Symbol >::equal(const Node * a, const Node * b)
{
    if (a == b) return true;
    if (a->hash != b->hash || a->size != b->size) return false;
    return compare(a, b) == 0;
}

// Union: flatten, drop ∅, sort, remove duplicates; drop ε if some other
// alternative is nullable.
template < typename Symbol >
typename Regex< Symbol >::NodePtr Regex< Symbol >::alt_(std::vector< NodePtr > v)
{
    std::vector< NodePtr > flat;
    bool has_eps = false;
    for (const NodePtr & p : v)
    {
        if (p->kind == Kind::UNION)
            flat.insert(flat.end(), p->kids.begin(), p->kids.end());
        else if (p->kind != Kind::EMPTY)
            flat.push_back(p);
    }
    for (const NodePtr & p : flat) has_eps = has_eps || p->kind == Kind::EPSILON;

    // ε | r r*  =  ε | r* r  =  r*
    if (has_eps)
    {
        for (NodePtr & p : flat)
        {
            if (p->kind != Kind::CONCAT) continue;
            const auto & ks = p->kids;
            if (ks.back()->kind == Kind::STAR)
            {
                NodePtr head = cat_(std::vector< NodePtr >(ks.begin(), ks.end() - 1));
                if (equal(head.get(), ks.back()->kids[0].get())) { p = ks.back(); continue; }
            }
            if (ks.front()->kind == Kind::STAR)
            {
                NodePtr tail = cat_(std::vector< NodePtr >(ks.begin() + 1, ks.end()));
                if (equal(tail.get(), ks.front()->kids[0].get())) p = ks.front();
            }
        }
    }

    std::sort(flat.begin(), flat.end(),
              [](const NodePtr & a, const NodePtr & b)
              { return compare(a.get(), b.get()) < 0; });
    flat.erase(std::unique(flat.begin(), flat.end(),
                           [](const NodePtr & a, const NodePtr & b)
                           { return equal(a.get(), b.get()); }),
               flat.end());

    // r | r*  =  r*
    std::vector< NodePtr > kept;
    for (const NodePtr & p : flat)
    {
        bool covered = false;
        for (const NodePtr & q : flat)
            if (q->kind == Kind::STAR && equal(q->kids[0].get(), p.get()))
                covered = true;
        if (!covered) kept.push_back(p);
    }
    flat.swap(kept);

    if (flat.size() > 1 && flat[0]->kind == Kind::EPSILON)
    {
        bool other_nullable = false;
        for (std::size_t i = 1; i < flat.size(); ++i)
            other_nullable = other_nullable || flat[i]->nullable;
        if (other_nullable) flat.erase(flat.begin());
    }
    if (flat.empty()) return empty_node();
    if (flat.size() == 1) return flat[0];
    return make(Kind::UNION, std::nullopt, std::move(flat));
}

// Concatenation: flatten, ∅ absorbs everything, drop ε, r* r* = r*.
template < typename Symbol >
typename Regex< Symbol >::NodePtr Regex< Symbol >::cat_(std::vector< NodePtr > v)
{
    std::vector< NodePtr > flat;
    auto push = [&](const NodePtr & p)
    {
        if (p->kind == Kind::STAR && !flat.empty()
            && equal(flat.back().get(), p.get()))
            return;
        flat.push_back(p);
    };
    for (const NodePtr & p : v)
    {
        if (p->kind == Kind::EMPTY) return empty_node();
        if (p->kind == Kind::CONCAT)
            for (const NodePtr & k : p->kids) push(k);
        else if (p->kind != Kind::EPSILON)
            push(p);
    }
    if (flat.empty()) return epsilon_node();
    if (flat.size() == 1) return flat[0];
    return make(Kind::CONCAT, std::nullopt, std::move(flat));
}

// Star: ∅* = ε* = ε, r** = r*, (ε|r)* = r*.
template < typename Symbol >
typename Regex< Symbol >::NodePtr Regex< Symbol >::star_(const NodePtr & p)
{
    if (p->kind == Kind::EMPTY || p->kind == Kind::EPSILON) return epsilon_node();
    if (p->kind == Kind::STAR) return p;
    if (p->kind == Kind::UNION && p->kids[0]->kind == Kind::EPSILON)
    {
        std::vector< NodePtr > rest(p->kids.begin() + 1, p->kids.end());
        return star_(alt_(rest));
    }
    return make(Kind::STAR, std::nullopt, {p});
}

// Brzozowski derivative d_a(r) = { w : a w in L(r) }.
template < typename Symbol >
typename Regex< Symbol >::NodePtr
Regex< Symbol >::deriv(const NodePtr & p, const Symbol & a)
{
    switch (p->kind)
    {
        case Kind::EMPTY:
        case Kind::EPSILON:
            return empty_node();
        case Kind::SYMBOL:
            return (*p->sym == a) ? epsilon_node() : empty_node();
        case Kind::STAR:
            return cat_({deriv(p->kids[0], a), p});
        case Kind::UNION:
        {
            std::vector< NodePtr > v;
            for (const NodePtr & k : p->kids) v.push_back(deriv(k, a));
            return alt_(std::move(v));
        }
        case Kind::CONCAT:
        {
            // d(r1 r2...rn) = d(r1) r2...rn  |  d(r2...rn) if r1 is nullable
            std::vector< NodePtr > rest(p->kids.begin() + 1, p->kids.end());
            NodePtr tail = cat_(rest);
            NodePtr first = cat_({deriv(p->kids[0], a), tail});
            if (!p->kids[0]->nullable) return first;
            return alt_({first, deriv(tail, a)});
        }
    }
    return empty_node();
}

template < typename Symbol >
template < typename Word >
bool Regex< Symbol >::accepts(const Word & w) const
{
    NodePtr r = root_;
    for (const auto & a : w)
    {
        r = deriv(r, a);
        if (r->kind == Kind::EMPTY) return false;
    }
    return r->nullable;
}

template < typename Symbol >
std::unordered_set< Symbol > Regex< Symbol >::symbols() const
{
    std::unordered_set< Symbol > S;
    std::vector< const Node * > stack{root_.get()};
    while (!stack.empty())
    {
        const Node * p = stack.back(); stack.pop_back();
        if (p->kind == Kind::SYMBOL) S.insert(*p->sym);
        for (const auto & k : p->kids) stack.push_back(k.get());
    }
    return S;
}

//-----------------------------------------------------------------------------
// Thompson's construction: every subexpression becomes a fragment with one
// start state and one final state, glued together with epsilon moves.
//-----------------------------------------------------------------------------
template < typename Symbol >
NFA< Symbol, int >
Regex< Symbol >::to_NFA(const std::unordered_set< Symbol > & Sigma) const
{
    typedef NFA< Symbol, int > N;
    for (const Symbol & a : symbols())
        if (!is_member(a, Sigma))
            throw std::invalid_argument("Regex::to_NFA: symbol "
                                        + automata_detail::str(a)
                                        + " is not in Sigma");
    typename N::Delta_type delta;
    typename N::Epsilon_type eps;
    int count = 0;

    std::function< std::pair< int, int >(const Node *) > build =
        [&](const Node * p) -> std::pair< int, int >
    {
        int s = count++;
        switch (p->kind)
        {
            case Kind::EMPTY:
                return {s, count++};
            case Kind::EPSILON:
            {
                int f = count++;
                eps[s].insert(f);
                return {s, f};
            }
            case Kind::SYMBOL:
            {
                int f = count++;
                delta[{s, *p->sym}].insert(f);
                return {s, f};
            }
            case Kind::UNION:
            {
                std::vector< std::pair< int, int > > parts;
                for (const auto & k : p->kids) parts.push_back(build(k.get()));
                int f = count++;
                for (const auto & sf : parts)
                {
                    eps[s].insert(sf.first);
                    eps[sf.second].insert(f);
                }
                return {s, f};
            }
            case Kind::CONCAT:
            {
                int last = s;
                for (const auto & k : p->kids)
                {
                    auto sf = build(k.get());
                    eps[last].insert(sf.first);
                    last = sf.second;
                }
                return {s, last};
            }
            case Kind::STAR:
            {
                auto sf = build(p->kids[0].get());
                int f = count++;
                eps[s].insert(sf.first);
                eps[s].insert(f);
                eps[sf.second].insert(sf.first);
                eps[sf.second].insert(f);
                return {s, f};
            }
        }
        return {s, s};
    };

    auto sf = build(root_.get());
    std::unordered_set< int > Q;
    for (int i = 0; i < count; ++i) Q.insert(i);
    return N(Sigma, Q, sf.first, {sf.second}, delta, eps);
}

//-----------------------------------------------------------------------------
// Printing
//-----------------------------------------------------------------------------
template < typename Symbol >
std::string Regex< Symbol >::symbol_text(const Symbol & a)
{
    static const std::string meta = "|*+?()<>\\";
    std::string s = automata_detail::str(a);
    if (s.size() == 1)
    {
        unsigned char c = static_cast< unsigned char >(s[0]);
        if (meta.find(s[0]) != std::string::npos || std::isspace(c))
            return "\\" + s;
        return s;
    }
    std::string t = "<";
    for (char c : s)
    {
        if (c == '>' || c == '\\') t += '\\';
        t += c;
    }
    return t + ">";
}

// prec: 0 = union context, 1 = concatenation context, 2 = star operand
template < typename Symbol >
std::string Regex< Symbol >::to_str(const Node * p, int prec)
{
    switch (p->kind)
    {
        case Kind::EMPTY:   return "∅";
        case Kind::EPSILON: return "ε";
        case Kind::SYMBOL:  return symbol_text(*p->sym);
        case Kind::STAR:    return to_str(p->kids[0].get(), 2) + "*";
        case Kind::CONCAT:
        {
            std::string s;
            for (const auto & k : p->kids) s += to_str(k.get(), 1);
            return prec > 1 ? "(" + s + ")" : s;
        }
        case Kind::UNION:
        {
            std::string s;
            for (std::size_t i = 0; i < p->kids.size(); ++i)
            {
                if (i > 0) s += "|";
                s += to_str(p->kids[i].get(), 0);
            }
            return prec > 0 ? "(" + s + ")" : s;
        }
    }
    return "";
}

//-----------------------------------------------------------------------------
// Parsing (recursive descent)
//     union  ::= concat ('|' concat)*
//     concat ::= postfix*
//     postfix::= atom ('*' | '+' | '?')*
//     atom   ::= '(' union ')' | symbol | 'ε' | '∅'
//-----------------------------------------------------------------------------
template < typename Symbol >
template < typename Func >
struct Regex< Symbol >::Parser
{
    const std::string & text;
    std::size_t pos;
    Func & make_symbol;

    [[noreturn]] void error(const std::string & msg) const
    {
        throw std::invalid_argument("Regex::parse: " + msg + " at position "
                                    + std::to_string(pos) + " in \"" + text
                                    + "\"");
    }

    void skip_space()
    {
        while (pos < text.size()
               && std::isspace(static_cast< unsigned char >(text[pos])))
            ++pos;
    }

    bool at(const std::string & s) const
    {
        return text.compare(pos, s.size(), s) == 0;
    }

    NodePtr parse_union()
    {
        std::vector< NodePtr > alts{parse_concat()};
        skip_space();
        while (pos < text.size() && text[pos] == '|')
        {
            ++pos;
            alts.push_back(parse_concat());
            skip_space();
        }
        return alt_(std::move(alts));
    }

    NodePtr parse_concat()
    {
        std::vector< NodePtr > factors;
        for (;;)
        {
            skip_space();
            if (pos >= text.size() || text[pos] == '|' || text[pos] == ')') break;
            factors.push_back(parse_postfix());
        }
        return cat_(std::move(factors));
    }

    NodePtr parse_postfix()
    {
        NodePtr r = parse_atom();
        for (;;)
        {
            skip_space();
            if (pos >= text.size()) break;
            char c = text[pos];
            if (c == '*')      r = star_(r);
            else if (c == '+') r = cat_({r, star_(r)});
            else if (c == '?') r = alt_({epsilon_node(), r});
            else break;
            ++pos;
        }
        return r;
    }

    NodePtr sym(const std::string & s)
    {
        return make(Kind::SYMBOL, Symbol(make_symbol(s)), {});
    }

    NodePtr parse_atom()
    {
        skip_space();
        if (at("ε")) { pos += std::string("ε").size(); return epsilon_node(); }
        if (at("∅")) { pos += std::string("∅").size(); return empty_node(); }
        char c = text[pos];
        if (c == '(')
        {
            ++pos;
            NodePtr r = parse_union();
            skip_space();
            if (pos >= text.size() || text[pos] != ')') error("missing ')'");
            ++pos;
            return r;
        }
        if (c == '\\')
        {
            if (pos + 1 >= text.size()) error("dangling '\\'");
            pos += 2;
            return sym(std::string(1, text[pos - 1]));
        }
        if (c == '<')
        {
            std::string s;
            ++pos;
            while (pos < text.size() && text[pos] != '>')
            {
                if (text[pos] == '\\' && pos + 1 < text.size()) ++pos;
                s += text[pos++];
            }
            if (pos >= text.size()) error("missing '>'");
            ++pos;
            return sym(s);
        }
        if (c == '*' || c == '+' || c == '?') error("nothing to repeat");
        if (c == '>') error("unexpected '>'");
        ++pos;
        return sym(std::string(1, c));
    }
};

template < typename Symbol >
template < typename Func >
Regex< Symbol > Regex< Symbol >::parse(const std::string & text, Func make_symbol)
{
    Parser< Func > p{text, 0, make_symbol};
    NodePtr r = p.parse_union();
    p.skip_space();
    if (p.pos < text.size()) p.error("unexpected ')'");
    return Regex(r);
}

template < typename Symbol >
Regex< Symbol > Regex< Symbol >::parse(const std::string & text)
{
    if constexpr (std::is_same< Symbol, char >::value)
    {
        return parse(text, [](const std::string & s)
                     {
                         if (s.size() != 1)
                             throw std::invalid_argument(
                                 "Regex<char>::parse: <" + s
                                 + "> is not a single character");
                         return s[0];
                     });
    }
    else if constexpr (std::is_same< Symbol, std::string >::value)
    {
        return parse(text, [](const std::string & s) { return s; });
    }
    else
    {
        static_assert(std::is_same< Symbol, char >::value
                      || std::is_same< Symbol, std::string >::value,
                      "Regex::parse(text) needs Symbol = char or std::string; "
                      "use Regex::parse(text, make_symbol) instead");
        return Regex();
    }
}

template < typename Symbol >
std::string to_string(const Regex< Symbol > & r)
{
    return r.str();
}

template < typename Symbol >
std::ostream & operator<<(std::ostream & out, const Regex< Symbol > & r)
{
    return out << r.str();
}

namespace std
{
    template < typename Symbol >
    struct hash< Regex< Symbol > >
    {
        std::size_t operator()(const Regex< Symbol > & r) const { return r.hash(); }
    };
}

#include "NFA.h"

#endif
