//=============================================================================
// CFG.h
//
// Context-free grammar G = (V, Sigma, R, S) over a symbol type T (variables
// and terminals are both values of type T; V and Sigma must be disjoint).
//
//     CFG< std::string >::Rules_type R = {
//         {"S", {"a", "S", "b"}},
//         {"S", {}}                       // S -> ε
//     };
//     CFG< std::string > G({"S"}, {"a", "b"}, R, "S");
//     auto G2 = CFG< std::string >::from_string("S -> a S b | ε");
//
//     G(w)               // membership (CYK)
//     G.parse_tree(w)    // a parse tree (std::optional), CYK
//     G.CYK_table(w)     // the CYK table
//     G.to_PDA()         // equivalent PDA (accepts by empty stack)
//
// The CYK parser works for every CFG (epsilon rules, unit rules, long right
// hand sides, unit cycles, ...).  Instead of converting G to Chomsky normal
// form it uses the "2NF" variant of Lange and Leiss (2009): only long right
// hand sides are split into binary ones; epsilon and unit rules are handled
// inside the CYK table with the precomputed nullable set and unit relation.
// This keeps the grammar small (linear size) and lets the parser return
// parse trees for the *original* grammar.
//=============================================================================
#ifndef CFG_H
#define CFG_H

#include "STL_util.h"
#include "PDA.h"

#include <initializer_list>
#include <optional>

//=============================================================================
// Parse trees
//=============================================================================
template < typename T >
struct ParseTree
{
    T symbol;
    bool terminal;
    std::vector< ParseTree > children;   // empty for terminals and for A -> ε

    ParseTree(const T & s, bool is_terminal,
              std::vector< ParseTree > kids = std::vector< ParseTree >())
        : symbol(s), terminal(is_terminal), children(std::move(kids))
    {}

    // the leaves (terminals) from left to right
    std::vector< T > yield() const
    {
        std::vector< T > w;
        yield_(w);
        return w;
    }

    // (S a (S ε) b)
    std::string str() const
    {
        if (terminal) return automata_detail::str(symbol);
        std::string s = "(" + automata_detail::str(symbol);
        if (children.empty()) s += " ε";
        for (const ParseTree & c : children) s += " " + c.str();
        return s + ")";
    }

    // one node per line, indented
    std::string pretty() const
    {
        std::string s = automata_detail::str(symbol) + "\n";
        pretty_(s, "");
        return s;
    }

    bool operator==(const ParseTree & t) const
    {
        return symbol == t.symbol && terminal == t.terminal
               && children == t.children;
    }
    bool operator!=(const ParseTree & t) const { return !(*this == t); }

private:
    void yield_(std::vector< T > & w) const
    {
        if (terminal) w.push_back(symbol);
        for (const ParseTree & c : children) c.yield_(w);
    }

    void pretty_(std::string & s, const std::string & indent) const
    {
        if (!terminal && children.empty())
        {
            s += indent + "`-- ε\n";
            return;
        }
        for (std::size_t i = 0; i < children.size(); ++i)
        {
            bool last = (i + 1 == children.size());
            s += indent + (last ? "`-- " : "|-- ")
                 + automata_detail::str(children[i].symbol) + "\n";
            if (!children[i].terminal)
                children[i].pretty_(s, indent + (last ? "    " : "|   "));
        }
    }
};

template < typename T >
std::string to_string(const ParseTree< T > & t) { return t.str(); }

template < typename T >
std::ostream & operator<<(std::ostream & out, const ParseTree< T > & t)
{
    return out << t.str();
}

//=============================================================================
// CFG
//=============================================================================
template < typename T >
class CFG
{
public:
    typedef T                                   symbol_type;
    typedef std::unordered_set< T >             Symbols_type;
    typedef std::pair< T, std::vector< T > >    Rule_type;
    typedef std::vector< Rule_type >            Rules_type;
    typedef std::vector< T >                    Word_type;
    typedef std::vector< std::vector< Symbols_type > > Table_type;

    // Checks that V and Sigma are disjoint, S is in V, every left hand side
    // is in V and every right hand side is in (V u Sigma)*.
    CFG(const Symbols_type & V, const Symbols_type & Sigma,
        const Rules_type & R, const T & S);

    // Grammar from text, for T = std::string or char.  One rule per line (or
    // separated by ';'), alternatives separated by '|', "ε" or nothing for
    // the empty string.  The left hand sides are the variables, the first
    // one is the start variable, every other symbol is a terminal.
    //   std::string: symbols are separated by whitespace  "E -> E + T | T"
    //   char:        every non-blank character is a symbol "S -> aSb | ε"
    static CFG from_string(const std::string & text);

    const Symbols_type & V() const { return V_; }
    const Symbols_type & Sigma() const { return Sigma_; }
    const Rules_type & R() const { return R_; }
    const T & S() const { return S_; }

    //-------------------------------------------------------------------------
    // CYK
    //-------------------------------------------------------------------------
    template < typename Word >
    bool accepts(const Word & w) const;

    template < typename Word >
    bool operator()(const Word & w) const { return accepts(w); }

    bool operator()(std::initializer_list< T > w) const { return accepts(w); }

    template < typename Word >
    std::optional< ParseTree< T > > parse_tree(const Word & w) const;

    // table[len - 1][i] = { A in V : A =>* w[i] ... w[i + len - 1] }
    template < typename Word >
    Table_type CYK_table(const Word & w) const;

    // The set of variables that derive ε.
    Symbols_type nullable() const;

    //-------------------------------------------------------------------------
    // Equivalent PDA with one state 0, stack alphabet V u Sigma, Z0 = S,
    // accepting by empty stack (top-down / "expand-match" construction).
    //-------------------------------------------------------------------------
    PDA< T, int, T > to_PDA() const;

    std::string str() const;

private:
    struct BRule { int lhs; int len; int rhs[2]; };
    struct Unit  { int X; int rule; int kind; };
    // kind 0: X -> Y;  1: X -> Y C with C nullable;  2: X -> C Y with C nullable
    struct Back  { int type; int rule; int arg; };
    // type 1: terminal; 2: binary rule, arg = split; 3: unit, arg = kind

    struct Chart
    {
        std::size_t n = 0;
        std::vector< std::vector< char > > in;
        std::vector< std::vector< Back > > back;
        std::size_t idx(std::size_t i, std::size_t j) const { return i * (n + 1) + j; }
    };

    template < typename Word >
    bool fill_(const Word & w, Chart & chart, bool want_back) const;
    std::vector< ParseTree< T > > expand_(const Chart & c, int X, std::size_t i,
                                          std::size_t j) const;
    std::vector< ParseTree< T > > children_(const Chart & c, int X, std::size_t i,
                                            std::size_t j) const;

    Symbols_type V_, Sigma_;
    Rules_type R_;
    T S_;

    std::vector< T > syms_;                       // original symbols, then helpers
    std::unordered_map< T, int > id_;
    std::size_t norig_;
    std::vector< char > term_;
    std::vector< BRule > brules_;
    std::vector< int > binary_;
    std::vector< char > nullable_;
    std::vector< int > eps_rule_;
    std::vector< std::vector< Unit > > unit_in_;
    int start_;
};

//=============================================================================
// Implementation
//=============================================================================
template < typename T >
CFG< T >::CFG(const Symbols_type & V, const Symbols_type & Sigma,
              const Rules_type & R, const T & S)
    : V_(V), Sigma_(Sigma), R_(R), S_(S)
{
    using automata_detail::str;
    for (const T & a : Sigma_)
        if (is_member(a, V_))
            throw std::invalid_argument("CFG: " + str(a)
                                        + " is both a variable and a terminal");
    if (!is_member(S_, V_))
        throw std::invalid_argument("CFG: start variable " + str(S_)
                                    + " is not in V");

    for (const T & A : automata_detail::sorted< T >(V_))
    {
        id_[A] = int(syms_.size()); syms_.push_back(A); term_.push_back(0);
    }
    for (const T & a : automata_detail::sorted< T >(Sigma_))
    {
        id_[a] = int(syms_.size()); syms_.push_back(a); term_.push_back(1);
    }
    norig_ = syms_.size();
    start_ = id_[S_];

    // binarize: A -> X1 X2 ... Xk  becomes  A -> X1 H1, H1 -> X2 H2, ...,
    // H(k-2) -> X(k-1) Xk.  Helpers get the left hand side's symbol value
    // (they never appear in parse trees).
    for (const Rule_type & r : R_)
    {
        if (!is_member(r.first, V_))
            throw std::invalid_argument("CFG: left hand side " + str(r.first)
                                        + " is not in V");
        std::vector< int > rhs;
        for (const T & X : r.second)
        {
            auto it = id_.find(X);
            if (it == id_.end())
                throw std::invalid_argument("CFG: symbol " + str(X)
                                            + " in a rule for " + str(r.first)
                                            + " is not in V or Sigma");
            rhs.push_back(it->second);
        }
        int lhs = id_[r.first];
        while (rhs.size() > 2)
        {
            int H = int(syms_.size());
            syms_.push_back(r.first);
            term_.push_back(0);
            brules_.push_back({lhs, 2, {rhs[0], H}});
            rhs.erase(rhs.begin());
            lhs = H;
        }
        BRule b{lhs, int(rhs.size()), {-1, -1}};
        for (std::size_t t = 0; t < rhs.size(); ++t) b.rhs[t] = rhs[t];
        brules_.push_back(b);
    }

    const std::size_t m = syms_.size();
    for (std::size_t r = 0; r < brules_.size(); ++r)
        if (brules_[r].len == 2) binary_.push_back(int(r));

    // nullable symbols (with the rule that first made each one nullable)
    nullable_.assign(m, 0);
    eps_rule_.assign(m, -1);
    for (bool changed = true; changed;)
    {
        changed = false;
        for (std::size_t r = 0; r < brules_.size(); ++r)
        {
            const BRule & b = brules_[r];
            if (nullable_[b.lhs]) continue;
            bool all = true;
            for (int t = 0; t < b.len; ++t) all = all && nullable_[b.rhs[t]];
            if (all) { nullable_[b.lhs] = 1; eps_rule_[b.lhs] = int(r); changed = true; }
        }
    }

    // unit relation: X => Y in one step (possibly next to a nullable symbol)
    unit_in_.assign(m, std::vector< Unit >());
    for (std::size_t r = 0; r < brules_.size(); ++r)
    {
        const BRule & b = brules_[r];
        if (b.len == 1) unit_in_[b.rhs[0]].push_back({b.lhs, int(r), 0});
        if (b.len == 2)
        {
            if (nullable_[b.rhs[1]]) unit_in_[b.rhs[0]].push_back({b.lhs, int(r), 1});
            if (nullable_[b.rhs[0]]) unit_in_[b.rhs[1]].push_back({b.lhs, int(r), 2});
        }
    }
}

//-----------------------------------------------------------------------------
// CYK.  Cell (i, j) holds every symbol that derives w[i..j).
//   (i, i+1): the terminal w[i];
//   longer:   X for every binary rule X -> Y Z with Y in (i, h), Z in (h, j);
//   then close under the unit relation: X -> Y, X -> Y C, X -> C Y with C
//   nullable.  Backpointers record how each symbol entered the cell.
//-----------------------------------------------------------------------------
template < typename T >
template < typename Word >
bool CFG< T >::fill_(const Word & w, Chart & chart, bool want_back) const
{
    std::vector< int > word;
    for (const auto & a : w)
    {
        auto it = id_.find(a);
        if (it == id_.end() || !term_[it->second]) return false;
        word.push_back(it->second);
    }
    const std::size_t n = word.size(), m = syms_.size();
    chart.n = n;
    chart.in.assign((n + 1) * (n + 1), std::vector< char >());
    if (want_back) chart.back.assign((n + 1) * (n + 1), std::vector< Back >());
    if (n == 0) return nullable_[start_] != 0;

    std::vector< int > members;
    for (std::size_t len = 1; len <= n; ++len)
        for (std::size_t i = 0; i + len <= n; ++i)
        {
            const std::size_t j = i + len, c = chart.idx(i, j);
            auto & in = chart.in[c];
            in.assign(m, 0);
            if (want_back) chart.back[c].assign(m, Back{0, -1, -1});
            members.clear();
            auto add = [&](int X, const Back & b)
            {
                in[X] = 1;
                members.push_back(X);
                if (want_back) chart.back[c][X] = b;
            };

            if (len == 1)
                add(word[i], Back{1, -1, -1});
            else
                for (int r : binary_)
                {
                    const BRule & b = brules_[r];
                    if (in[b.lhs]) continue;
                    for (std::size_t h = i + 1; h < j; ++h)
                        if (chart.in[chart.idx(i, h)][b.rhs[0]]
                            && chart.in[chart.idx(h, j)][b.rhs[1]])
                        {
                            add(b.lhs, Back{2, r, int(h)});
                            break;
                        }
                }

            for (std::size_t t = 0; t < members.size(); ++t)
                for (const Unit & u : unit_in_[members[t]])
                    if (!in[u.X]) add(u.X, Back{3, u.rule, u.kind});
        }
    return chart.in[chart.idx(0, n)][start_] != 0;
}

template < typename T >
template < typename Word >
bool CFG< T >::accepts(const Word & w) const
{
    Chart chart;
    return fill_(w, chart, false);
}

template < typename T >
std::vector< ParseTree< T > >
CFG< T >::expand_(const Chart & c, int X, std::size_t i, std::size_t j) const
{
    if (term_[X]) return {ParseTree< T >(syms_[X], true)};
    std::vector< ParseTree< T > > kids = children_(c, X, i, j);
    if (std::size_t(X) >= norig_) return kids;               // helper symbol
    return {ParseTree< T >(syms_[X], false, std::move(kids))};
}

template < typename T >
std::vector< ParseTree< T > >
CFG< T >::children_(const Chart & c, int X, std::size_t i, std::size_t j) const
{
    std::vector< ParseTree< T > > kids;
    auto append = [&](std::vector< ParseTree< T > > v)
    {
        for (auto & t : v) kids.push_back(std::move(t));
    };
    if (i == j)                                       // X =>* ε
    {
        const BRule & b = brules_[eps_rule_[X]];
        for (int t = 0; t < b.len; ++t) append(expand_(c, b.rhs[t], i, i));
        return kids;
    }
    const Back & bp = c.back[c.idx(i, j)][X];
    if (bp.type != 2 && bp.type != 3) return kids;
    const BRule & b = brules_[bp.rule];
    if (bp.type == 2)
    {
        append(expand_(c, b.rhs[0], i, bp.arg));
        append(expand_(c, b.rhs[1], bp.arg, j));
    }
    else if (bp.type == 3)
    {
        if (bp.arg == 0) append(expand_(c, b.rhs[0], i, j));
        if (bp.arg == 1)
        {
            append(expand_(c, b.rhs[0], i, j));
            append(expand_(c, b.rhs[1], j, j));
        }
        if (bp.arg == 2)
        {
            append(expand_(c, b.rhs[0], i, i));
            append(expand_(c, b.rhs[1], i, j));
        }
    }
    return kids;
}

template < typename T >
template < typename Word >
std::optional< ParseTree< T > > CFG< T >::parse_tree(const Word & w) const
{
    Chart chart;
    if (!fill_(w, chart, true)) return std::nullopt;
    return std::move(expand_(chart, start_, 0, chart.n)[0]);
}

template < typename T >
template < typename Word >
typename CFG< T >::Table_type CFG< T >::CYK_table(const Word & w) const
{
    Chart chart;
    fill_(w, chart, false);
    const std::size_t n = chart.n;
    Table_type table;
    if (chart.in.empty() || n == 0) return table;
    for (std::size_t len = 1; len <= n; ++len)
    {
        table.emplace_back();
        for (std::size_t i = 0; i + len <= n; ++i)
        {
            Symbols_type cell;
            const auto & in = chart.in[chart.idx(i, i + len)];
            if (!in.empty())
                for (std::size_t X = 0; X < norig_; ++X)
                    if (in[X] && !term_[X]) cell.insert(syms_[X]);
            table.back().push_back(cell);
        }
    }
    return table;
}

template < typename T >
typename CFG< T >::Symbols_type CFG< T >::nullable() const
{
    Symbols_type N;
    for (std::size_t X = 0; X < norig_; ++X)
        if (nullable_[X]) N.insert(syms_[X]);
    return N;
}

template < typename T >
PDA< T, int, T > CFG< T >::to_PDA() const
{
    typedef PDA< T, int, T > P;
    typename P::Delta_type delta;
    typename P::Epsilon_type eps;
    typedef typename P::Move_type Move;
    for (const T & a : Sigma_)                                      // match
        delta[typename P::Key_type(0, a, a)].insert(Move(0, std::vector< T >()));
    for (const Rule_type & r : R_)                                  // expand
        eps[typename P::EpsKey_type(0, r.first)].insert(Move(0, r.second));
    return P(Sigma_, V_ | Sigma_, {0}, 0, S_, {}, delta, eps, P::EMPTY_STACK);
}

template < typename T >
std::string CFG< T >::str() const
{
    using automata_detail::str;
    std::string s;
    s += "V:     " + std::to_string(V_) + "\n";
    s += "Sigma: " + std::to_string(Sigma_) + "\n";
    s += "S:     " + str(S_) + "\n";
    s += "R:\n";
    std::vector< T > order;
    std::unordered_map< T, std::vector< std::string > > alts;
    for (const Rule_type & r : R_)
    {
        if (alts.find(r.first) == alts.end()) order.push_back(r.first);
        std::string rhs;
        for (const T & X : r.second) rhs += (rhs.empty() ? "" : " ") + str(X);
        alts[r.first].push_back(rhs.empty() ? "ε" : rhs);
    }
    for (const T & A : order)
    {
        s += "  " + str(A) + " ->";
        const auto & v = alts[A];
        for (std::size_t i = 0; i < v.size(); ++i)
            s += (i == 0 ? " " : " | ") + v[i];
        s += "\n";
    }
    return s;
}

template < typename T >
CFG< T > CFG< T >::from_string(const std::string & text)
{
    static_assert(std::is_same< T, std::string >::value
                  || std::is_same< T, char >::value,
                  "CFG::from_string needs T = std::string or char");
    const std::string EPS = "ε";

    auto trim = [](const std::string & s)
    {
        std::size_t b = s.find_first_not_of(" \t\r\n");
        std::size_t e = s.find_last_not_of(" \t\r\n");
        return b == std::string::npos ? std::string() : s.substr(b, e - b + 1);
    };
    auto tokens = [&](const std::string & s)
    {
        std::vector< T > v;
        if constexpr (std::is_same< T, std::string >::value)
        {
            std::istringstream in(s);
            std::string tok;
            while (in >> tok)
                if (tok != EPS) v.push_back(tok);
        }
        else
        {
            for (std::size_t i = 0; i < s.size(); ++i)
            {
                if (s.compare(i, EPS.size(), EPS) == 0) { i += EPS.size() - 1; continue; }
                if (!std::isspace(static_cast< unsigned char >(s[i]))) v.push_back(s[i]);
            }
        }
        return v;
    };

    std::vector< std::pair< std::string, std::string > > lines;  // (lhs, rhs text)
    std::string cur;
    std::vector< std::string > raw;
    for (char ch : text)
    {
        if (ch == '\n' || ch == ';') { raw.push_back(cur); cur.clear(); }
        else cur += ch;
    }
    raw.push_back(cur);
    for (const std::string & line : raw)
    {
        if (trim(line).empty()) continue;
        std::size_t arrow = line.find("->");
        std::size_t alen = 2;
        if (arrow == std::string::npos) { arrow = line.find("→"); alen = std::string("→").size(); }
        if (arrow == std::string::npos)
            throw std::invalid_argument("CFG::from_string: no '->' in \"" + line + "\"");
        lines.emplace_back(trim(line.substr(0, arrow)), line.substr(arrow + alen));
    }
    if (lines.empty()) throw std::invalid_argument("CFG::from_string: no rules");

    Symbols_type V, Sigma;
    Rules_type R;
    std::vector< T > lhss;
    for (const auto & l : lines)
    {
        std::vector< T > lhs = tokens(l.first);
        if (lhs.size() != 1)
            throw std::invalid_argument("CFG::from_string: bad left hand side \""
                                        + l.first + "\"");
        lhss.push_back(lhs[0]);
        V.insert(lhs[0]);
    }
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        std::string alt;
        std::vector< std::string > alternatives;
        for (char ch : lines[i].second)
        {
            if (ch == '|') { alternatives.push_back(alt); alt.clear(); }
            else alt += ch;
        }
        alternatives.push_back(alt);
        for (const std::string & a : alternatives)
        {
            std::vector< T > rhs = tokens(a);
            for (const T & X : rhs)
                if (!is_member(X, V)) Sigma.insert(X);
            R.emplace_back(lhss[i], rhs);
        }
    }
    return CFG(V, Sigma, R, lhss[0]);
}

template < typename T >
std::string to_string(const CFG< T > & G) { return G.str(); }

template < typename T >
std::ostream & operator<<(std::ostream & out, const CFG< T > & G)
{
    return out << G.str();
}

#endif
