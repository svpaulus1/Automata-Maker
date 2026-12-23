//=============================================================================
// PDA.h
//
// Pushdown automaton (Hopcroft-Motwani-Ullman style)
//     P = (Sigma, Gamma, Q, q0, Z0, F, delta, epsilon)
// with three template parameters: input symbols, states, stack symbols.
//
//     delta[{q, a, X}]  = {{p, {Y1, Y2, ...}}, ...}   read a, pop X, push Y1Y2...
//     epsilon[{q, X}]   = {{p, {Y1, ...}}, ...}       epsilon move
//
// Y1 becomes the new top of the stack; an empty vector pops X.  A PDA
// accepts by final state (default) or by empty stack.
//
//     PDA< char, std::string, char > P(Sigma, Gamma, Q, q0, Z0, F, delta, eps);
//     P(w)          // exact decision (see below)
//     P.IDs(w)      // an accepting computation, as (state, input, stack) IDs
//
// Deciding acceptance.  Simulating all computations breadth-first does not
// terminate in general (epsilon moves can push forever).  Instead the
// library decides acceptance exactly: the PDA is combined with the input
// word into a pushdown system whose control locations are (state, position)
// pairs, and the set of all reachable configurations is computed with the
// post* saturation algorithm (Bouajjani-Esparza-Maler / Schwoon).  That set
// is regular and is represented by a finite automaton, so the procedure
// always terminates, in time polynomial in |w| and the size of P.
//=============================================================================
#ifndef PDA_H
#define PDA_H

#include "STL_util.h"

#include <initializer_list>
#include <queue>

template < typename Symbol, typename State, typename Stack >
class PDA
{
public:
    typedef Symbol                                           symbol_type;
    typedef State                                            state_type;
    typedef Stack                                            stack_type;
    typedef std::unordered_set< Symbol >                     Sigma_type;
    typedef std::unordered_set< Stack >                      Gamma_type;
    typedef std::unordered_set< State >                      States_type;
    typedef std::pair< State, std::vector< Stack > >         Move_type;
    typedef std::unordered_set< Move_type >                  Moves_type;
    typedef std::tuple< State, Symbol, Stack >               Key_type;
    typedef std::unordered_map< Key_type, Moves_type >       Delta_type;
    typedef std::pair< State, Stack >                        EpsKey_type;
    typedef std::unordered_map< EpsKey_type, Moves_type >    Epsilon_type;
    typedef std::vector< Symbol >                            Word_type;
    // ID = (state, remaining input, stack with the top first)
    typedef std::tuple< State, Word_type, std::vector< Stack > > ID_type;

    enum Acceptance { FINAL_STATE, EMPTY_STACK };

    PDA(const Sigma_type & Sigma,
        const Gamma_type & Gamma,
        const States_type & Q,
        const State & q0,
        const Stack & Z0,
        const States_type & F,
        const Delta_type & delta,
        const Epsilon_type & epsilon = Epsilon_type(),
        Acceptance mode = FINAL_STATE);

    const Sigma_type & Sigma() const { return Sigma_; }
    const Gamma_type & Gamma() const { return Gamma_; }
    const States_type & Q() const { return Q_; }
    const State & q0() const { return q0_; }
    const Stack & Z0() const { return Z0_; }
    const States_type & F() const { return F_; }
    const Delta_type & delta() const { return delta_; }
    const Epsilon_type & epsilon() const { return epsilon_; }
    Acceptance mode() const { return mode_; }

    // Exact decision procedure (post* saturation).
    template < typename Word >
    bool accepts(const Word & w) const;

    template < typename Word >
    bool operator()(const Word & w) const { return accepts(w); }

    bool operator()(std::initializer_list< Symbol > w) const
    {
        return accepts(w);
    }

    // A shortest accepting computation (found by breadth-first search, which
    // is guaranteed to terminate because the word is known to be accepted),
    // or an empty vector if w is rejected.  Throws std::runtime_error if
    // more than max_ids IDs would have to be explored.
    template < typename Word >
    std::vector< ID_type > IDs(const Word & w,
                               std::size_t max_ids = 1000000) const;

    std::string str() const;

private:
    typedef std::pair< int, std::vector< int > > IMove;   // (state, push)

    template < typename Word >
    bool word_ids(const Word & w, std::vector< int > & ids) const;

    Sigma_type   Sigma_;
    Gamma_type   Gamma_;
    States_type  Q_;
    State        q0_;
    Stack        Z0_;
    States_type  F_;
    Delta_type   delta_;
    Epsilon_type epsilon_;
    Acceptance   mode_;

    std::vector< Symbol >               syms_;
    std::unordered_map< Symbol, int >   sym_index_;
    std::vector< Stack >                stack_syms_;
    std::unordered_map< Stack, int >    stack_index_;
    std::vector< State >                states_;
    std::unordered_map< State, int >    state_index_;
    std::vector< std::vector< IMove > > in_moves_;    // [(q * k + a) * g + X]
    std::vector< std::vector< IMove > > eps_moves_;   // [q * g + X]
    std::vector< char >                 final_;
    int start_, bottom_;
};

//=============================================================================
// Implementation
//=============================================================================
template < typename Symbol, typename State, typename Stack >
PDA< Symbol, State, Stack >::PDA(const Sigma_type & Sigma,
                                 const Gamma_type & Gamma,
                                 const States_type & Q,
                                 const State & q0,
                                 const Stack & Z0,
                                 const States_type & F,
                                 const Delta_type & delta,
                                 const Epsilon_type & epsilon,
                                 Acceptance mode)
    : Sigma_(Sigma), Gamma_(Gamma), Q_(Q), q0_(q0), Z0_(Z0), F_(F),
      delta_(delta), epsilon_(epsilon), mode_(mode)
{
    using automata_detail::str;

    if (!is_member(q0_, Q_))
        throw std::invalid_argument("PDA: q0 = " + str(q0_) + " is not in Q");
    if (!is_member(Z0_, Gamma_))
        throw std::invalid_argument("PDA: Z0 = " + str(Z0_) + " is not in Gamma");
    for (const State & f : F_)
        if (!is_member(f, Q_))
            throw std::invalid_argument("PDA: F is not a subset of Q ("
                                        + str(f) + " is not in Q)");

    syms_ = automata_detail::sorted< Symbol >(Sigma_);
    for (std::size_t i = 0; i < syms_.size(); ++i) sym_index_[syms_[i]] = int(i);
    stack_syms_ = automata_detail::sorted< Stack >(Gamma_);
    for (std::size_t i = 0; i < stack_syms_.size(); ++i)
        stack_index_[stack_syms_[i]] = int(i);
    states_.assign(Q_.begin(), Q_.end());
    for (std::size_t i = 0; i < states_.size(); ++i) state_index_[states_[i]] = int(i);

    const std::size_t k = syms_.size(), g = stack_syms_.size();
    auto state_id = [&](const State & q, const std::string & where)
    {
        auto it = state_index_.find(q);
        if (it == state_index_.end())
            throw std::invalid_argument("PDA: " + where + ": " + str(q)
                                        + " is not in Q");
        return it->second;
    };
    auto stack_id = [&](const Stack & X, const std::string & where)
    {
        auto it = stack_index_.find(X);
        if (it == stack_index_.end())
            throw std::invalid_argument("PDA: " + where + ": " + str(X)
                                        + " is not in Gamma");
        return it->second;
    };
    auto convert = [&](const Moves_type & moves, const std::string & where)
    {
        std::vector< IMove > v;
        for (const Move_type & m : moves)
        {
            IMove im;
            im.first = state_id(m.first, where);
            for (const Stack & Y : m.second) im.second.push_back(stack_id(Y, where));
            v.push_back(im);
        }
        return v;
    };

    in_moves_.assign(states_.size() * k * g, std::vector< IMove >());
    for (const auto & kv : delta_)
    {
        const State & q = std::get< 0 >(kv.first);
        const Symbol & a = std::get< 1 >(kv.first);
        const Stack & X = std::get< 2 >(kv.first);
        std::string where = "delta(" + str(q) + ", " + str(a) + ", " + str(X) + ")";
        int qi = state_id(q, where);
        auto ai = sym_index_.find(a);
        if (ai == sym_index_.end())
            throw std::invalid_argument("PDA: " + where + ": " + str(a)
                                        + " is not in Sigma");
        int Xi = stack_id(X, where);
        auto v = convert(kv.second, where);
        auto & dest = in_moves_[(qi * k + ai->second) * g + Xi];
        dest.insert(dest.end(), v.begin(), v.end());
    }
    eps_moves_.assign(states_.size() * g, std::vector< IMove >());
    for (const auto & kv : epsilon_)
    {
        std::string where = "epsilon(" + str(kv.first.first) + ", "
                            + str(kv.first.second) + ")";
        int qi = state_id(kv.first.first, where);
        int Xi = stack_id(kv.first.second, where);
        auto v = convert(kv.second, where);
        auto & dest = eps_moves_[qi * g + Xi];
        dest.insert(dest.end(), v.begin(), v.end());
    }
    final_.assign(states_.size(), 0);
    for (const State & f : F_) final_[state_index_[f]] = 1;
    start_ = state_index_[q0_];
    bottom_ = stack_index_[Z0_];
}

template < typename Symbol, typename State, typename Stack >
template < typename Word >
bool PDA< Symbol, State, Stack >::word_ids(const Word & w,
                                           std::vector< int > & ids) const
{
    ids.clear();
    for (const auto & a : w)
    {
        auto it = sym_index_.find(a);
        if (it == sym_index_.end()) return false;
        ids.push_back(it->second);
    }
    return true;
}

//-----------------------------------------------------------------------------
// post* saturation.
//
// Pushdown system: control locations (q, i) = "in state q having read i
// symbols", plus extra locations used to split pushes of more than 2
// symbols.  Rules <p, X> -> <p', w> with |w| <= 2.
//
// A P-automaton represents a regular set of configurations: configuration
// <p, w> is in the set iff the automaton has a path from p labeled w to the
// final state sf.  Starting from the automaton for {<(q0, 0), Z0>}, post*
// adds transitions until the automaton represents all reachable
// configurations (Schwoon 2002, Algorithm 2).
//-----------------------------------------------------------------------------
template < typename Symbol, typename State, typename Stack >
template < typename Word >
bool PDA< Symbol, State, Stack >::accepts(const Word & w) const
{
    std::vector< int > word;
    if (!word_ids(w, word)) return false;

    const int n = static_cast< int >(word.size());
    const int k = static_cast< int >(syms_.size());
    const int G = static_cast< int >(stack_syms_.size());
    const int nq = static_cast< int >(states_.size());
    auto loc = [&](int q, int i) { return q * (n + 1) + i; };

    struct Rule { int p, X, p2, len, g1, g2; };
    std::vector< Rule > rules;
    int nloc = nq * (n + 1);

    auto add_rule = [&](int p, int X, int p2, const std::vector< int > & push)
    {
        const int m = static_cast< int >(push.size());
        if (m <= 2)
        {
            rules.push_back({p, X, p2, m, m > 0 ? push[0] : -1, m > 1 ? push[1] : -1});
            return;
        }
        // <p, X> -> <r1, Y(m-1) Y(m)> -> ... -> <p2, Y1 Y2 ... Ym>
        int r = nloc++;
        rules.push_back({p, X, r, 2, push[m - 2], push[m - 1]});
        for (int t = m - 2; t >= 1; --t)
        {
            int r2 = (t == 1) ? p2 : nloc++;
            rules.push_back({r, push[t], r2, 2, push[t - 1], push[t]});
            r = r2;
        }
    };

    std::vector< std::vector< int > > positions(k);
    for (int i = 0; i < n; ++i) positions[word[i]].push_back(i);
    for (int q = 0; q < nq; ++q)
        for (int X = 0; X < G; ++X)
        {
            for (const IMove & m : eps_moves_[q * G + X])
                for (int i = 0; i <= n; ++i)
                    add_rule(loc(q, i), X, loc(m.first, i), m.second);
            for (int a = 0; a < k; ++a)
                for (const IMove & m : in_moves_[(q * k + a) * G + X])
                    for (int i : positions[a])
                        add_rule(loc(q, i), X, loc(m.first, i + 1), m.second);
        }

    std::vector< std::vector< int > > by_head(static_cast< std::size_t >(nloc) * G);
    for (std::size_t r = 0; r < rules.size(); ++r)
        by_head[static_cast< std::size_t >(rules[r].p) * G + rules[r].X].push_back(int(r));

    // automaton states: locations [0, nloc), sf = nloc, then mid states
    const int sf = nloc;
    int nstates = nloc + 1;
    std::unordered_map< std::uint64_t, int > mid_state;
    auto mid = [&](int p2, int g1)
    {
        std::uint64_t key = std::uint64_t(p2) * G + g1;
        auto it = mid_state.find(key);
        if (it != mid_state.end()) return it->second;
        mid_state.emplace(key, nstates);
        return nstates++;
    };

    typedef std::tuple< int, int, int > Trans;          // (from, label, to)
    std::unordered_set< Trans > rel;
    std::unordered_map< int, std::vector< std::pair< int, int > > > out;
    std::unordered_map< int, std::vector< int > > eps_in;
    std::vector< Trans > work{Trans(loc(start_, 0), bottom_, sf)};

    auto insert_rel = [&](const Trans & t)
    {
        if (!rel.insert(t).second) return false;
        out[std::get< 0 >(t)].emplace_back(std::get< 1 >(t), std::get< 2 >(t));
        if (std::get< 1 >(t) < 0) eps_in[std::get< 2 >(t)].push_back(std::get< 0 >(t));
        return true;
    };

    while (!work.empty())
    {
        Trans t = work.back(); work.pop_back();
        if (!insert_rel(t)) continue;
        const int p = std::get< 0 >(t), gamma = std::get< 1 >(t), q = std::get< 2 >(t);
        if (gamma >= 0)
        {
            if (p >= nloc) continue;     // not a control location
            for (int r : by_head[static_cast< std::size_t >(p) * G + gamma])
            {
                const Rule & R = rules[r];
                if (R.len == 0)
                    work.emplace_back(R.p2, -1, q);
                else if (R.len == 1)
                    work.emplace_back(R.p2, R.g1, q);
                else
                {
                    int m = mid(R.p2, R.g1);
                    work.emplace_back(R.p2, R.g1, m);
                    if (insert_rel(Trans(m, R.g2, q)))
                    {
                        auto it = eps_in.find(m);
                        if (it != eps_in.end())
                            for (int p2 : it->second) work.emplace_back(p2, R.g2, q);
                    }
                }
            }
        }
        else
        {
            auto it = out.find(q);
            if (it != out.end())
            {
                std::vector< std::pair< int, int > > edges = it->second;
                for (const auto & e : edges) work.emplace_back(p, e.first, e.second);
            }
        }
    }

    // search the saturated automaton
    auto reaches_sf = [&](int from, bool eps_only)
    {
        std::vector< char > seen(nstates, 0);
        std::vector< int > stack{from};
        seen[from] = 1;
        while (!stack.empty())
        {
            int x = stack.back(); stack.pop_back();
            if (x == sf) return true;
            auto it = out.find(x);
            if (it == out.end()) continue;
            for (const auto & e : it->second)
                if ((!eps_only || e.first < 0) && !seen[e.second])
                {
                    seen[e.second] = 1;
                    stack.push_back(e.second);
                }
        }
        return false;
    };

    for (int q = 0; q < nq; ++q)
    {
        if (mode_ == FINAL_STATE && final_[q] && reaches_sf(loc(q, n), false))
            return true;
        if (mode_ == EMPTY_STACK && reaches_sf(loc(q, n), true))
            return true;
    }
    return false;
}

template < typename Symbol, typename State, typename Stack >
template < typename Word >
std::vector< typename PDA< Symbol, State, Stack >::ID_type >
PDA< Symbol, State, Stack >::IDs(const Word & w, std::size_t max_ids) const
{
    std::vector< int > word;
    if (!word_ids(w, word) || !accepts(w)) return {};

    const int n = static_cast< int >(word.size());
    const std::size_t k = syms_.size(), G = stack_syms_.size();
    typedef std::tuple< int, int, std::vector< int > > Config;   // stack top at back
    std::vector< Config > configs;
    std::vector< int > parent;
    std::unordered_set< Config > seen;

    auto accepting = [&](const Config & c)
    {
        if (std::get< 1 >(c) != n) return false;
        return mode_ == FINAL_STATE ? final_[std::get< 0 >(c)] != 0
                                    : std::get< 2 >(c).empty();
    };
    auto push_config = [&](Config c, int par)
    {
        if (seen.insert(c).second)
        {
            configs.push_back(std::move(c));
            parent.push_back(par);
        }
    };

    push_config(Config(start_, 0, std::vector< int >{bottom_}), -1);
    for (std::size_t t = 0; t < configs.size(); ++t)
    {
        if (accepting(configs[t]))
        {
            std::vector< ID_type > ret;
            for (int x = int(t); x >= 0; x = parent[x])
            {
                const Config & c = configs[x];
                Word_type rest;
                for (int i = std::get< 1 >(c); i < n; ++i) rest.push_back(syms_[word[i]]);
                std::vector< Stack > st;
                const auto & s = std::get< 2 >(c);
                for (auto it = s.rbegin(); it != s.rend(); ++it) st.push_back(stack_syms_[*it]);
                ret.emplace_back(states_[std::get< 0 >(c)], rest, st);
            }
            std::reverse(ret.begin(), ret.end());
            return ret;
        }
        if (configs.size() > max_ids)
            throw std::runtime_error("PDA::IDs: more than "
                                     + std::to_string(max_ids) + " IDs explored");
        const int q = std::get< 0 >(configs[t]);
        const int i = std::get< 1 >(configs[t]);
        const std::vector< int > stack = std::get< 2 >(configs[t]);
        if (stack.empty()) continue;
        const int X = stack.back();
        auto apply = [&](const IMove & m, int i2)
        {
            std::vector< int > s(stack.begin(), stack.end() - 1);
            for (auto it = m.second.rbegin(); it != m.second.rend(); ++it) s.push_back(*it);
            push_config(Config(m.first, i2, std::move(s)), int(t));
        };
        for (const IMove & m : eps_moves_[q * G + X]) apply(m, i);
        if (i < n)
            for (const IMove & m : in_moves_[(q * k + word[i]) * G + X]) apply(m, i + 1);
    }
    return {};
}

template < typename Symbol, typename State, typename Stack >
std::string PDA< Symbol, State, Stack >::str() const
{
    using automata_detail::str;
    std::string s;
    s += "Sigma: " + std::to_string(Sigma_) + "\n";
    s += "Gamma: " + std::to_string(Gamma_) + "\n";
    s += "Q:     " + std::to_string(Q_) + "\n";
    s += "q0:    " + str(q0_) + "\n";
    s += "Z0:    " + str(Z0_) + "\n";
    s += "F:     " + std::to_string(F_) + "\n";
    s += std::string("accept by ")
         + (mode_ == FINAL_STATE ? "final state" : "empty stack") + "\n";
    std::vector< std::string > lines;
    for (const auto & kv : delta_)
        lines.push_back("delta(" + str(std::get< 0 >(kv.first)) + ", "
                        + str(std::get< 1 >(kv.first)) + ", "
                        + str(std::get< 2 >(kv.first)) + ") = "
                        + std::to_string(kv.second));
    for (const auto & kv : epsilon_)
        lines.push_back("delta(" + str(kv.first.first) + ", ε, "
                        + str(kv.first.second) + ") = "
                        + std::to_string(kv.second));
    std::sort(lines.begin(), lines.end());
    for (const auto & line : lines) s += "  " + line + "\n";
    return s;
}

template < typename Symbol, typename State, typename Stack >
std::string to_string(const PDA< Symbol, State, Stack > & P)
{
    return P.str();
}

template < typename Symbol, typename State, typename Stack >
std::ostream & operator<<(std::ostream & out, const PDA< Symbol, State, Stack > & P)
{
    return out << P.str();
}

#endif
