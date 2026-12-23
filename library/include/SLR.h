//=============================================================================
// SLR.h
//
// Shift-reduce parser: SLR(1) (Simple LR) parser generated from a CFG.
//
//     auto G = CFG< std::string >::from_string(
//         "E -> E + T | T ; T -> T * F | F ; F -> ( E ) | id");
//     SLRParser< std::string > P(G);     // throws if G is not SLR(1)
//     P(w)                               // membership
//     P.parse(w)                         // parse tree (std::optional)
//     P.trace(w)                         // the shift/reduce steps
//     P.table_str()                      // ACTION / GOTO table
//
// Construction (Dragon book, 4.6): the canonical collection of LR(0) item
// sets of the augmented grammar S' -> S, FIRST and FOLLOW sets, then
//     ACTION[I, a] = shift J      if A -> x.ay is in I and GOTO(I, a) = J
//     ACTION[I, a] = reduce A->x  if A -> x. is in I and a is in FOLLOW(A)
//     ACTION[I, $] = accept       if S' -> S. is in I
// Two different actions in the same entry are a conflict, and then the
// grammar is not SLR(1); the constructor reports all conflicts.
//=============================================================================
#ifndef SLR_H
#define SLR_H

#include "CFG.h"

#include <iterator>
#include <map>
#include <set>

template < typename T >
class SLRParser
{
public:
    explicit SLRParser(const CFG< T > & G);

    template < typename Word >
    std::optional< ParseTree< T > > parse(const Word & w) const
    {
        return run_(w, nullptr);
    }

    template < typename Word >
    bool accepts(const Word & w) const { return parse(w).has_value(); }

    template < typename Word >
    bool operator()(const Word & w) const { return accepts(w); }

    // One line per step:  stack | remaining input | action
    template < typename Word >
    std::vector< std::string > trace(const Word & w) const
    {
        std::vector< std::string > lines;
        run_(w, &lines);
        return lines;
    }

    std::size_t num_states() const { return states_.size(); }
    std::string table_str() const;
    std::string items_str() const;     // the LR(0) item sets

private:
    typedef std::pair< int, int > Item;               // (rule, dot)
    struct Action { char type; int arg; };            // 's', 'r', 'a'

    std::string sym_str(int X) const
    {
        if (X == end_) return "$";
        if (X == aug_) return automata_detail::str(syms_[start_]) + "'";
        return automata_detail::str(syms_[X]);
    }
    bool is_var(int X) const { return X == aug_ || (X < end_ && !term_[X]); }
    std::vector< Item > closure_(std::vector< Item > items) const;
    std::string action_str(const Action & a) const
    {
        if (a.type == 's') return "s" + std::to_string(a.arg);
        if (a.type == 'r') return "r" + std::to_string(a.arg);
        return "acc";
    }

    template < typename Word >
    std::optional< ParseTree< T > > run_(const Word & w,
                                         std::vector< std::string > * lines) const;

    std::vector< T > syms_;
    std::unordered_map< T, int > id_;
    std::vector< char > term_;
    int end_, aug_, start_;
    std::vector< std::pair< int, std::vector< int > > > rules_;
    std::vector< std::vector< int > > rules_of_;
    std::vector< std::vector< Item > > states_;
    std::vector< std::map< int, int > > goto_;
    std::vector< std::map< int, Action > > action_;
};

template < typename T >
SLRParser< T >::SLRParser(const CFG< T > & G)
{
    for (const T & A : automata_detail::sorted< T >(G.V()))
    {
        id_[A] = int(syms_.size()); syms_.push_back(A); term_.push_back(0);
    }
    for (const T & a : automata_detail::sorted< T >(G.Sigma()))
    {
        id_[a] = int(syms_.size()); syms_.push_back(a); term_.push_back(1);
    }
    end_ = int(syms_.size());
    aug_ = end_ + 1;
    start_ = id_.at(G.S());
    const int m = aug_ + 1;

    rules_.push_back({aug_, {start_}});
    for (const auto & r : G.R())
    {
        std::vector< int > rhs;
        for (const T & X : r.second) rhs.push_back(id_.at(X));
        rules_.push_back({id_.at(r.first), rhs});
    }
    rules_of_.assign(m, std::vector< int >());
    for (std::size_t r = 0; r < rules_.size(); ++r)
        rules_of_[rules_[r].first].push_back(int(r));

    // nullable, FIRST, FOLLOW (terminal ids; end_ stands for $)
    std::vector< char > nullable(m, 0);
    std::vector< std::set< int > > first(m), follow(m);
    for (int X = 0; X < end_; ++X) if (term_[X]) first[X].insert(X);
    for (bool changed = true; changed;)
    {
        changed = false;
        for (const auto & r : rules_)
        {
            const int A = r.first;
            bool all = true;
            for (int X : r.second)
            {
                std::size_t before = first[A].size();
                first[A].insert(first[X].begin(), first[X].end());
                changed = changed || first[A].size() != before;
                if (!nullable[X]) { all = false; break; }
            }
            if (all && !nullable[A]) { nullable[A] = 1; changed = true; }
        }
    }
    follow[aug_].insert(end_);
    for (bool changed = true; changed;)
    {
        changed = false;
        for (const auto & r : rules_)
        {
            const auto & rhs = r.second;
            for (std::size_t t = 0; t < rhs.size(); ++t)
            {
                if (!is_var(rhs[t])) continue;
                std::size_t before = follow[rhs[t]].size();
                bool rest_nullable = true;
                for (std::size_t u = t + 1; u < rhs.size() && rest_nullable; ++u)
                {
                    follow[rhs[t]].insert(first[rhs[u]].begin(), first[rhs[u]].end());
                    rest_nullable = nullable[rhs[u]] != 0;
                }
                if (rest_nullable)
                    follow[rhs[t]].insert(follow[r.first].begin(), follow[r.first].end());
                changed = changed || follow[rhs[t]].size() != before;
            }
        }
    }

    // canonical collection of LR(0) item sets
    std::map< std::vector< Item >, int > index;
    states_.push_back(closure_({Item(0, 0)}));
    index[states_[0]] = 0;
    for (std::size_t s = 0; s < states_.size(); ++s)
    {
        goto_.emplace_back();
        std::map< int, std::vector< Item > > kernels;
        for (const Item & it : states_[s])
        {
            const auto & rhs = rules_[it.first].second;
            if (it.second < int(rhs.size()))
                kernels[rhs[it.second]].push_back(Item(it.first, it.second + 1));
        }
        for (auto & kv : kernels)
        {
            std::vector< Item > J = closure_(kv.second);
            auto found = index.find(J);
            int j;
            if (found == index.end())
            {
                j = int(states_.size());
                index[J] = j;
                states_.push_back(J);
            }
            else j = found->second;
            goto_[s][kv.first] = j;
        }
    }

    // ACTION table
    std::vector< std::string > conflicts;
    action_.assign(states_.size(), std::map< int, Action >());
    auto set_action = [&](int s, int a, Action act)
    {
        auto it = action_[s].find(a);
        if (it == action_[s].end()) { action_[s][a] = act; return; }
        if (it->second.type == act.type && it->second.arg == act.arg) return;
        conflicts.push_back("state " + std::to_string(s) + " on " + sym_str(a) + ": "
                            + action_str(it->second) + " / " + action_str(act));
    };
    for (std::size_t s = 0; s < states_.size(); ++s)
        for (const Item & it : states_[s])
        {
            const auto & rhs = rules_[it.first].second;
            if (it.second < int(rhs.size()))
            {
                int X = rhs[it.second];
                if (!is_var(X)) set_action(int(s), X, Action{'s', goto_[s].at(X)});
            }
            else if (it.first == 0)
                set_action(int(s), end_, Action{'a', 0});
            else
                for (int a : follow[rules_[it.first].first])
                    set_action(int(s), a, Action{'r', it.first});
        }
    if (!conflicts.empty())
    {
        std::string msg = "SLRParser: the grammar is not SLR(1):";
        for (const auto & c : conflicts) msg += "\n  " + c;
        throw std::invalid_argument(msg);
    }
}

template < typename T >
std::vector< typename SLRParser< T >::Item >
SLRParser< T >::closure_(std::vector< Item > items) const
{
    std::set< Item > seen(items.begin(), items.end());
    for (std::size_t t = 0; t < items.size(); ++t)
    {
        const auto & rhs = rules_[items[t].first].second;
        if (items[t].second >= int(rhs.size())) continue;
        int B = rhs[items[t].second];
        if (!is_var(B)) continue;
        for (int r : rules_of_[B])
            if (seen.insert(Item(r, 0)).second) items.push_back(Item(r, 0));
    }
    return std::vector< Item >(seen.begin(), seen.end());
}

template < typename T >
template < typename Word >
std::optional< ParseTree< T > >
SLRParser< T >::run_(const Word & w, std::vector< std::string > * lines) const
{
    std::vector< int > input;
    for (const auto & a : w)
    {
        auto it = id_.find(a);
        if (it == id_.end() || !term_[it->second])
        {
            if (lines) lines->push_back("error: " + automata_detail::str(a)
                                        + " is not a terminal");
            return std::nullopt;
        }
        input.push_back(it->second);
    }
    input.push_back(end_);

    std::vector< int > states{0}, symbols;
    std::vector< ParseTree< T > > trees;
    std::size_t pos = 0;
    for (;;)
    {
        const int s = states.back(), a = input[pos];
        auto it = action_[s].find(a);
        if (lines)
        {
            std::string st = "0";
            for (std::size_t i = 0; i < symbols.size(); ++i)
                st += " " + sym_str(symbols[i]) + " " + std::to_string(states[i + 1]);
            std::string in;
            for (std::size_t i = pos; i < input.size(); ++i)
                in += (i > pos ? " " : "") + sym_str(input[i]);
            std::string act;
            if (it == action_[s].end()) act = "error";
            else if (it->second.type == 's') act = "shift " + std::to_string(it->second.arg);
            else if (it->second.type == 'a') act = "accept";
            else
            {
                const auto & r = rules_[it->second.arg];
                act = "reduce " + sym_str(r.first) + " ->";
                if (r.second.empty()) act += " ε";
                for (int X : r.second) act += " " + sym_str(X);
            }
            lines->push_back(st + " | " + in + " | " + act);
        }
        if (it == action_[s].end()) return std::nullopt;
        const Action & act = it->second;
        if (act.type == 'a') return std::move(trees.back());
        if (act.type == 's')
        {
            trees.emplace_back(syms_[a], true);
            symbols.push_back(a);
            states.push_back(act.arg);
            ++pos;
        }
        else
        {
            const auto & r = rules_[act.arg];
            const std::size_t k = r.second.size();
            std::vector< ParseTree< T > > kids(std::make_move_iterator(trees.end() - k),
                                              std::make_move_iterator(trees.end()));
            trees.erase(trees.end() - k, trees.end());
            symbols.resize(symbols.size() - k);
            states.resize(states.size() - k);
            trees.emplace_back(syms_[r.first], false, std::move(kids));
            symbols.push_back(r.first);
            states.push_back(goto_[states.back()].at(r.first));
        }
    }
}

template < typename T >
std::string SLRParser< T >::table_str() const
{
    std::vector< int > terms, vars;
    for (int X = 0; X < end_; ++X) (term_[X] ? terms : vars).push_back(X);
    terms.push_back(end_);
    std::vector< std::string > header{"state"};
    for (int a : terms) header.push_back(sym_str(a));
    for (int A : vars) header.push_back(sym_str(A));
    std::vector< std::vector< std::string > > rows;
    for (std::size_t s = 0; s < states_.size(); ++s)
    {
        std::vector< std::string > row{std::to_string(s)};
        for (int a : terms)
        {
            auto it = action_[s].find(a);
            row.push_back(it == action_[s].end() ? "" : action_str(it->second));
        }
        for (int A : vars)
        {
            auto it = goto_[s].find(A);
            row.push_back(it == goto_[s].end() ? "" : std::to_string(it->second));
        }
        rows.push_back(row);
    }
    std::vector< std::size_t > width(header.size());
    for (std::size_t c = 0; c < header.size(); ++c)
    {
        width[c] = header[c].size();
        for (const auto & row : rows) width[c] = std::max(width[c], row[c].size());
    }
    auto line = [&](const std::vector< std::string > & row)
    {
        std::string s;
        for (std::size_t c = 0; c < row.size(); ++c)
            s += (c ? "  " : "") + automata_detail::pad(row[c], width[c]);
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s + "\n";
    };
    std::string s = line(header);
    for (const auto & row : rows) s += line(row);
    return s;
}

template < typename T >
std::string SLRParser< T >::items_str() const
{
    std::string s;
    for (std::size_t i = 0; i < states_.size(); ++i)
    {
        s += "I" + std::to_string(i) + ":\n";
        for (const Item & it : states_[i])
        {
            const auto & r = rules_[it.first];
            s += "  " + sym_str(r.first) + " ->";
            for (std::size_t t = 0; t <= r.second.size(); ++t)
            {
                if (int(t) == it.second) s += " .";
                if (t < r.second.size()) s += " " + sym_str(r.second[t]);
            }
            s += "\n";
        }
    }
    return s;
}

#endif
