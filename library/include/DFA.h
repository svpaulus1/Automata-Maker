//=============================================================================
// DFA.h
//
// Deterministic finite automaton M = (Sigma, Q, q0, F, delta) where the
// symbol type and the state type are template parameters.
//
//     typedef std::string S_t;
//     typedef std::string Q_t;
//     DFA< S_t, Q_t >::Delta_type delta;      // unordered_map< pair<Q,S>, Q >
//     delta[{q0, a}] = q1;  ...
//     DFA< S_t, Q_t > M(Sigma, Q, q0, F, delta);
//     M(w)            // true iff M accepts the word w (any container of S_t)
//     M.IDs(w)        // the computation as instantaneous descriptions
//
// Operations: complement, intersection (product construction), union,
// difference, conversion to NFA, minimization (Hopcroft), equivalence
// testing, renumbering of states, ...
//
// Internally the states and symbols are numbered 0, 1, 2, ... and delta is
// stored as an array, so running the automaton costs one hash lookup per
// input symbol.
//=============================================================================
#ifndef DFA_H
#define DFA_H

#include "STL_util.h"

#include <initializer_list>
#include <optional>
#include <queue>

template < typename Symbol, typename State > class NFA;

template < typename Symbol, typename State >
class DFA
{
public:
    typedef Symbol                                  symbol_type;
    typedef State                                   state_type;
    typedef std::unordered_set< Symbol >            Sigma_type;
    typedef std::unordered_set< State >             States_type;
    typedef std::pair< State, Symbol >              Key_type;
    typedef std::unordered_map< Key_type, State >   Delta_type;
    typedef std::vector< Symbol >                   Word_type;
    typedef std::pair< State, Word_type >           ID_type;

    // The constructor checks that q0 is in Q, F is a subset of Q, and that
    // delta is a total function from Q x Sigma to Q.  Throws
    // std::invalid_argument otherwise.
    DFA(const Sigma_type & Sigma,
        const States_type & Q,
        const State & q0,
        const States_type & F,
        const Delta_type & delta);

    //-------------------------------------------------------------------------
    // The 5-tuple
    //-------------------------------------------------------------------------
    const Sigma_type & Sigma() const { return Sigma_; }
    const States_type & Q() const { return Q_; }
    const State & q0() const { return q0_; }
    const States_type & F() const { return F_; }
    const Delta_type & delta() const { return delta_; }
    std::size_t size() const { return states_.size(); }   // |Q|

    //-------------------------------------------------------------------------
    // Transition function and its extension to words
    //-------------------------------------------------------------------------
    const State & delta(const State & q, const Symbol & a) const;

    template < typename Word >
    State delta_hat(const State & q, const Word & w) const;

    //-------------------------------------------------------------------------
    // Acceptance.  A symbol that is not in Sigma makes the word rejected.
    //-------------------------------------------------------------------------
    template < typename Word >
    bool accepts(const Word & w) const;

    template < typename Word >
    bool operator()(const Word & w) const { return accepts(w); }

    bool operator()(std::initializer_list< Symbol > w) const
    {
        return accepts(w);
    }

    // The computation (sequence of instantaneous descriptions) on w.
    // ID = (current state, remaining input).  The computation stops early if
    // a symbol is not in Sigma.
    template < typename Word >
    std::vector< ID_type > IDs(const Word & w) const;

    //-------------------------------------------------------------------------
    // Closure operations
    //-------------------------------------------------------------------------
    // L(complement) = Sigma* - L(M)
    DFA complement() const;
    DFA operator~() const { return complement(); }

    // Product construction (only reachable pairs are constructed).
    // The alphabet of the intersection is the intersection of the alphabets.
    template < typename State2 >
    DFA< Symbol, std::pair< State, State2 > >
    intersection(const DFA< Symbol, State2 > & M) const;

    template < typename State2 >
    DFA< Symbol, std::pair< State, State2 > >
    operator&(const DFA< Symbol, State2 > & M) const { return intersection(M); }

    // Union and difference require the same alphabet.
    template < typename State2 >
    DFA< Symbol, std::pair< State, State2 > >
    union_(const DFA< Symbol, State2 > & M) const;

    template < typename State2 >
    DFA< Symbol, std::pair< State, State2 > >
    operator|(const DFA< Symbol, State2 > & M) const { return union_(M); }

    template < typename State2 >
    DFA< Symbol, std::pair< State, State2 > >
    difference(const DFA< Symbol, State2 > & M) const;

    template < typename State2 >
    DFA< Symbol, std::pair< State, State2 > >
    operator-(const DFA< Symbol, State2 > & M) const { return difference(M); }

    //-------------------------------------------------------------------------
    // Conversions
    //-------------------------------------------------------------------------
    NFA< Symbol, State > to_NFA() const;

    // Minimal DFA (Hopcroft's algorithm).  Unreachable states are removed
    // and every state of the result is a block of equivalent states of M.
    DFA< Symbol, std::unordered_set< State > > minimize() const;

    // The same DFA without unreachable states.
    DFA reachable() const;

    // Rename the reachable states 0, 1, 2, ... in breadth-first order from
    // q0 (q0 becomes 0).  Unreachable states are dropped.
    DFA< Symbol, int > renumber() const;

    // Rename every state q to f(q).  f must be one-to-one on Q.
    template < typename Func >
    auto map_states(Func f) const
        -> DFA< Symbol, std::decay_t< decltype(f(std::declval< const State & >())) > >;

    //-------------------------------------------------------------------------
    // Decision procedures
    //-------------------------------------------------------------------------
    bool is_empty() const;                       // L(M) = {} ?

    // A shortest word accepted by exactly one of the two DFAs (the alphabets
    // must be equal); std::nullopt if L(M) = L(M2).
    template < typename State2 >
    std::optional< Word_type >
    distinguishing_word(const DFA< Symbol, State2 > & M) const;

    template < typename State2 >
    bool equivalent(const DFA< Symbol, State2 > & M) const
    {
        return !distinguishing_word(M).has_value();
    }

    // All accepted words of length <= max_len, in shortlex order.
    std::vector< Word_type > accepted_words(std::size_t max_len) const;

    //-------------------------------------------------------------------------
    // Printing
    //-------------------------------------------------------------------------
    std::string str() const;

private:
    template < typename S2, typename Q2 > friend class DFA;
    template < typename S2, typename Q2 > friend class NFA;

    std::size_t k() const { return syms_.size(); }
    int next(int q, int a) const { return trans_[q * syms_.size() + a]; }
    std::vector< int > reachable_indices() const;

    template < typename State2, typename Pred >
    DFA< Symbol, std::pair< State, State2 > >
    product_(const DFA< Symbol, State2 > & M, const Sigma_type & Sigma,
             Pred accept) const;

    Sigma_type  Sigma_;
    States_type Q_;
    State       q0_;
    States_type F_;
    Delta_type  delta_;

    std::vector< Symbol >               syms_;        // canonical order
    std::unordered_map< Symbol, int >   sym_index_;
    std::vector< State >                states_;
    std::unordered_map< State, int >    state_index_;
    std::vector< int >                  trans_;       // trans_[q * k + a]
    std::vector< char >                 final_;
    int                                 start_;
};

//=============================================================================
// Implementation
//=============================================================================
template < typename Symbol, typename State >
DFA< Symbol, State >::DFA(const Sigma_type & Sigma,
                          const States_type & Q,
                          const State & q0,
                          const States_type & F,
                          const Delta_type & delta)
    : Sigma_(Sigma), Q_(Q), q0_(q0), F_(F), delta_(delta)
{
    using automata_detail::str;

    if (!is_member(q0_, Q_))
        throw std::invalid_argument("DFA: q0 = " + str(q0_) + " is not in Q");
    for (const State & f : F_)
        if (!is_member(f, Q_))
            throw std::invalid_argument("DFA: F is not a subset of Q ("
                                        + str(f) + " is not in Q)");

    syms_ = automata_detail::sorted< Symbol >(Sigma_);
    for (std::size_t i = 0; i < syms_.size(); ++i)
        sym_index_[syms_[i]] = static_cast< int >(i);

    states_.assign(Q_.begin(), Q_.end());
    state_index_.reserve(states_.size());
    for (std::size_t i = 0; i < states_.size(); ++i)
        state_index_[states_[i]] = static_cast< int >(i);

    trans_.assign(states_.size() * syms_.size(), -1);
    for (const auto & kv : delta_)
    {
        const State & q = kv.first.first;
        const Symbol & a = kv.first.second;
        const State & p = kv.second;
        auto qi = state_index_.find(q);
        if (qi == state_index_.end())
            throw std::invalid_argument("DFA: delta(" + str(q) + ", " + str(a)
                                        + "): " + str(q) + " is not in Q");
        auto ai = sym_index_.find(a);
        if (ai == sym_index_.end())
            throw std::invalid_argument("DFA: delta(" + str(q) + ", " + str(a)
                                        + "): " + str(a) + " is not in Sigma");
        auto pi = state_index_.find(p);
        if (pi == state_index_.end())
            throw std::invalid_argument("DFA: delta(" + str(q) + ", " + str(a)
                                        + ") = " + str(p) + " is not in Q");
        trans_[qi->second * syms_.size() + ai->second] = pi->second;
    }
    for (std::size_t q = 0; q < states_.size(); ++q)
        for (std::size_t a = 0; a < syms_.size(); ++a)
            if (trans_[q * syms_.size() + a] < 0)
                throw std::invalid_argument("DFA: delta is not total: delta("
                                            + str(states_[q]) + ", "
                                            + str(syms_[a]) + ") is undefined");

    final_.assign(states_.size(), 0);
    for (const State & f : F_) final_[state_index_[f]] = 1;
    start_ = state_index_[q0_];
}

template < typename Symbol, typename State >
const State & DFA< Symbol, State >::delta(const State & q, const Symbol & a) const
{
    auto it = delta_.find(Key_type(q, a));
    if (it == delta_.end())
        throw std::out_of_range("DFA::delta: (" + automata_detail::str(q)
                                + ", " + automata_detail::str(a)
                                + ") is not in Q x Sigma");
    return it->second;
}

template < typename Symbol, typename State >
template < typename Word >
State DFA< Symbol, State >::delta_hat(const State & q, const Word & w) const
{
    auto qi = state_index_.find(q);
    if (qi == state_index_.end())
        throw std::out_of_range("DFA::delta_hat: " + automata_detail::str(q)
                                + " is not in Q");
    int p = qi->second;
    for (const auto & a : w)
    {
        auto ai = sym_index_.find(a);
        if (ai == sym_index_.end())
            throw std::out_of_range("DFA::delta_hat: " + automata_detail::str(a)
                                    + " is not in Sigma");
        p = next(p, ai->second);
    }
    return states_[p];
}

template < typename Symbol, typename State >
template < typename Word >
bool DFA< Symbol, State >::accepts(const Word & w) const
{
    int q = start_;
    for (const auto & a : w)
    {
        auto ai = sym_index_.find(a);
        if (ai == sym_index_.end()) return false;
        q = next(q, ai->second);
    }
    return final_[q];
}

template < typename Symbol, typename State >
template < typename Word >
std::vector< typename DFA< Symbol, State >::ID_type >
DFA< Symbol, State >::IDs(const Word & w) const
{
    Word_type rest = automata_detail::to_vector< Symbol >(w);
    std::vector< ID_type > ret;
    int q = start_;
    ret.emplace_back(states_[q], rest);
    for (std::size_t i = 0; i < rest.size(); ++i)
    {
        auto ai = sym_index_.find(rest[i]);
        if (ai == sym_index_.end()) break;
        q = next(q, ai->second);
        ret.emplace_back(states_[q], Word_type(rest.begin() + i + 1, rest.end()));
    }
    return ret;
}

template < typename Symbol, typename State >
DFA< Symbol, State > DFA< Symbol, State >::complement() const
{
    return DFA(Sigma_, Q_, q0_, Q_ - F_, delta_);
}

template < typename Symbol, typename State >
template < typename State2, typename Pred >
DFA< Symbol, std::pair< State, State2 > >
DFA< Symbol, State >::product_(const DFA< Symbol, State2 > & M,
                               const Sigma_type & Sigma,
                               Pred accept) const
{
    typedef std::pair< State, State2 > P;
    typedef DFA< Symbol, P > Result;

    std::vector< Symbol > syms = automata_detail::sorted< Symbol >(Sigma);
    std::vector< int > a1, a2;
    for (const Symbol & a : syms)
    {
        a1.push_back(sym_index_.at(a));
        a2.push_back(M.sym_index_.at(a));
    }

    const std::uint64_t n2 = M.states_.size();
    std::unordered_map< std::uint64_t, int > seen;
    std::vector< std::pair< int, int > > order;
    auto visit = [&](int i, int j)
    {
        std::uint64_t key = std::uint64_t(i) * n2 + std::uint64_t(j);
        if (seen.emplace(key, 0).second) order.emplace_back(i, j);
    };

    typename Result::States_type Q, F;
    typename Result::Delta_type delta;
    visit(start_, M.start_);
    for (std::size_t t = 0; t < order.size(); ++t)
    {
        int i = order[t].first, j = order[t].second;
        P pq(states_[i], M.states_[j]);
        Q.insert(pq);
        if (accept(final_[i] != 0, M.final_[j] != 0)) F.insert(pq);
        for (std::size_t s = 0; s < syms.size(); ++s)
        {
            int i2 = next(i, a1[s]), j2 = M.next(j, a2[s]);
            visit(i2, j2);
            delta[{pq, syms[s]}] = P(states_[i2], M.states_[j2]);
        }
    }
    return Result(Sigma, Q, P(q0_, M.q0_), F, delta);
}

template < typename Symbol, typename State >
template < typename State2 >
DFA< Symbol, std::pair< State, State2 > >
DFA< Symbol, State >::intersection(const DFA< Symbol, State2 > & M) const
{
    return product_(M, Sigma_ & M.Sigma(),
                    [](bool f1, bool f2) { return f1 && f2; });
}

template < typename Symbol, typename State >
template < typename State2 >
DFA< Symbol, std::pair< State, State2 > >
DFA< Symbol, State >::union_(const DFA< Symbol, State2 > & M) const
{
    if (Sigma_ != M.Sigma())
        throw std::invalid_argument("DFA::union_: the alphabets differ");
    return product_(M, Sigma_, [](bool f1, bool f2) { return f1 || f2; });
}

template < typename Symbol, typename State >
template < typename State2 >
DFA< Symbol, std::pair< State, State2 > >
DFA< Symbol, State >::difference(const DFA< Symbol, State2 > & M) const
{
    if (Sigma_ != M.Sigma())
        throw std::invalid_argument("DFA::difference: the alphabets differ");
    return product_(M, Sigma_, [](bool f1, bool f2) { return f1 && !f2; });
}

template < typename Symbol, typename State >
NFA< Symbol, State > DFA< Symbol, State >::to_NFA() const
{
    typename NFA< Symbol, State >::Delta_type d;
    for (const auto & kv : delta_) d[kv.first] = {kv.second};
    return NFA< Symbol, State >(Sigma_, Q_, q0_, F_, d);
}

template < typename Symbol, typename State >
std::vector< int > DFA< Symbol, State >::reachable_indices() const
{
    std::vector< char > seen(states_.size(), 0);
    std::vector< int > order{start_};
    seen[start_] = 1;
    for (std::size_t t = 0; t < order.size(); ++t)
        for (std::size_t a = 0; a < k(); ++a)
        {
            int p = next(order[t], static_cast< int >(a));
            if (!seen[p]) { seen[p] = 1; order.push_back(p); }
        }
    return order;
}

template < typename Symbol, typename State >
DFA< Symbol, State > DFA< Symbol, State >::reachable() const
{
    States_type Q, F;
    Delta_type delta;
    for (int q : reachable_indices())
    {
        Q.insert(states_[q]);
        if (final_[q]) F.insert(states_[q]);
        for (std::size_t a = 0; a < k(); ++a)
            delta[{states_[q], syms_[a]}] = states_[next(q, static_cast< int >(a))];
    }
    return DFA(Sigma_, Q, q0_, F, delta);
}

template < typename Symbol, typename State >
DFA< Symbol, int > DFA< Symbol, State >::renumber() const
{
    std::vector< int > order = reachable_indices();
    std::vector< int > num(states_.size(), -1);
    for (std::size_t i = 0; i < order.size(); ++i)
        num[order[i]] = static_cast< int >(i);
    std::unordered_set< int > Q, F;
    typename DFA< Symbol, int >::Delta_type delta;
    for (int q : order)
    {
        Q.insert(num[q]);
        if (final_[q]) F.insert(num[q]);
        for (std::size_t a = 0; a < k(); ++a)
            delta[{num[q], syms_[a]}] = num[next(q, static_cast< int >(a))];
    }
    return DFA< Symbol, int >(Sigma_, Q, 0, F, delta);
}

template < typename Symbol, typename State >
template < typename Func >
auto DFA< Symbol, State >::map_states(Func f) const
    -> DFA< Symbol, std::decay_t< decltype(f(std::declval< const State & >())) > >
{
    typedef std::decay_t< decltype(f(std::declval< const State & >())) > Q2;
    std::unordered_map< State, Q2 > g;
    std::unordered_set< Q2 > Q, F;
    for (const State & q : Q_)
    {
        Q2 q2 = f(q);
        g.emplace(q, q2);
        Q.insert(q2);
    }
    if (Q.size() != Q_.size())
        throw std::invalid_argument("DFA::map_states: f is not one-to-one");
    for (const State & q : F_) F.insert(g.at(q));
    typename DFA< Symbol, Q2 >::Delta_type delta;
    for (const auto & kv : delta_)
        delta[{g.at(kv.first.first), kv.first.second}] = g.at(kv.second);
    return DFA< Symbol, Q2 >(Sigma_, Q, g.at(q0_), F, delta);
}

//-----------------------------------------------------------------------------
// Hopcroft's minimization algorithm, O(k n log n).
//
// The partition of the (reachable) states is stored in one array elems in
// which every block occupies a contiguous range [first[B], end[B]).  While
// processing a splitter, the "marked" states of block B are moved to the
// front range [first[B], mid[B]), so a block is split in time proportional
// to the number of marked states.
//-----------------------------------------------------------------------------
template < typename Symbol, typename State >
DFA< Symbol, std::unordered_set< State > > DFA< Symbol, State >::minimize() const
{
    typedef std::unordered_set< State > Block;
    typedef DFA< Symbol, Block > Result;

    const std::vector< int > reach = reachable_indices();
    const int n = static_cast< int >(reach.size());
    const int K = static_cast< int >(k());
    std::vector< int > local(states_.size(), -1);
    for (int i = 0; i < n; ++i) local[reach[i]] = i;

    // inverse transitions: inv[a * n + p] = { q : delta(q, a) = p }
    std::vector< std::vector< int > > inv(static_cast< std::size_t >(K) * n);
    for (int i = 0; i < n; ++i)
        for (int a = 0; a < K; ++a)
            inv[static_cast< std::size_t >(a) * n + local[next(reach[i], a)]]
                .push_back(i);

    // partition data structure
    std::vector< int > elems(n), pos(n), block(n);
    std::vector< int > first, end, mid;
    {
        int f = 0;
        for (int pass = 0; pass < 2; ++pass)   // pass 0: final, pass 1: non-final
        {
            int b = static_cast< int >(first.size());
            int start = f;
            for (int i = 0; i < n; ++i)
                if ((final_[reach[i]] != 0) == (pass == 0))
                {
                    elems[f] = i; pos[i] = f; block[i] = b; ++f;
                }
            if (f > start)
            {
                first.push_back(start); end.push_back(f); mid.push_back(start);
            }
        }
    }

    std::vector< int > W;                       // blocks waiting to be splitters
    std::vector< char > inW(first.size(), 0);
    if (first.size() == 2)
    {
        int b = (end[0] - first[0] <= end[1] - first[1]) ? 0 : 1;
        W.push_back(b); inW[b] = 1;
    }

    std::vector< int > touched;
    auto mark = [&](int q)
    {
        int B = block[q];
        int i = pos[q];
        if (i < mid[B]) return;                 // already marked
        int j = mid[B];
        int r = elems[j];
        elems[j] = q; pos[q] = j;
        elems[i] = r; pos[r] = i;
        if (mid[B]++ == first[B]) touched.push_back(B);
    };

    std::vector< int > splitter;
    while (!W.empty())
    {
        int A = W.back(); W.pop_back(); inW[A] = 0;
        splitter.assign(elems.begin() + first[A], elems.begin() + end[A]);
        for (int a = 0; a < K; ++a)
        {
            for (int p : splitter)
                for (int q : inv[static_cast< std::size_t >(a) * n + p])
                    mark(q);
            for (int B : touched)
            {
                if (mid[B] == end[B]) { mid[B] = first[B]; continue; }
                // split B: the marked part becomes the new block Z
                int Z = static_cast< int >(first.size());
                first.push_back(first[B]);
                end.push_back(mid[B]);
                mid.push_back(first[B]);
                inW.push_back(0);
                first[B] = mid[B];
                for (int i = first[Z]; i < end[Z]; ++i) block[elems[i]] = Z;
                if (inW[B])
                {
                    W.push_back(Z); inW[Z] = 1;
                }
                else
                {
                    int smaller = (end[Z] - first[Z] <= end[B] - first[B]) ? Z : B;
                    W.push_back(smaller); inW[smaller] = 1;
                }
            }
            touched.clear();
        }
    }

    // build the quotient automaton
    const int nb = static_cast< int >(first.size());
    std::vector< Block > blocks(nb);
    for (int b = 0; b < nb; ++b)
        for (int i = first[b]; i < end[b]; ++i)
            blocks[b].insert(states_[reach[elems[i]]]);

    typename Result::States_type Q, F;
    typename Result::Delta_type delta;
    for (int b = 0; b < nb; ++b)
    {
        Q.insert(blocks[b]);
        int r = elems[first[b]];                 // representative
        if (final_[reach[r]]) F.insert(blocks[b]);
        for (int a = 0; a < K; ++a)
            delta[{blocks[b], syms_[a]}] = blocks[block[local[next(reach[r], a)]]];
    }
    return Result(Sigma_, Q, blocks[block[local[start_]]], F, delta);
}

template < typename Symbol, typename State >
bool DFA< Symbol, State >::is_empty() const
{
    for (int q : reachable_indices())
        if (final_[q]) return false;
    return true;
}

template < typename Symbol, typename State >
template < typename State2 >
std::optional< typename DFA< Symbol, State >::Word_type >
DFA< Symbol, State >::distinguishing_word(const DFA< Symbol, State2 > & M) const
{
    if (Sigma_ != M.Sigma())
        throw std::invalid_argument("DFA::distinguishing_word: the alphabets differ");

    // breadth-first search in the product automaton
    const std::uint64_t n2 = M.states_.size();
    std::unordered_map< std::uint64_t, std::pair< std::uint64_t, int > > parent;
    std::queue< std::uint64_t > queue;
    std::uint64_t s = std::uint64_t(start_) * n2 + M.start_;
    parent[s] = {s, -1};
    queue.push(s);
    while (!queue.empty())
    {
        std::uint64_t x = queue.front(); queue.pop();
        int i = static_cast< int >(x / n2), j = static_cast< int >(x % n2);
        if ((final_[i] != 0) != (M.final_[j] != 0))
        {
            Word_type w;
            while (x != s)
            {
                w.push_back(syms_[parent[x].second]);
                x = parent[x].first;
            }
            std::reverse(w.begin(), w.end());
            return w;
        }
        for (int a = 0; a < static_cast< int >(k()); ++a)
        {
            int j2 = M.next(j, M.sym_index_.at(syms_[a]));
            std::uint64_t y = std::uint64_t(next(i, a)) * n2 + j2;
            if (parent.emplace(y, std::make_pair(x, a)).second) queue.push(y);
        }
    }
    return std::nullopt;
}

template < typename Symbol, typename State >
std::vector< typename DFA< Symbol, State >::Word_type >
DFA< Symbol, State >::accepted_words(std::size_t max_len) const
{
    // states from which a final state can be reached
    std::vector< char > live(states_.size(), 0);
    for (std::size_t q = 0; q < states_.size(); ++q) live[q] = final_[q];
    for (bool changed = true; changed;)
    {
        changed = false;
        for (std::size_t q = 0; q < states_.size(); ++q)
            if (!live[q])
                for (std::size_t a = 0; a < k(); ++a)
                    if (live[next(static_cast< int >(q), static_cast< int >(a))])
                    {
                        live[q] = 1; changed = true; break;
                    }
    }

    std::vector< Word_type > ret;
    std::vector< std::pair< int, Word_type > > level{{start_, Word_type()}};
    for (std::size_t len = 0; len <= max_len && !level.empty(); ++len)
    {
        std::vector< std::pair< int, Word_type > > next_level;
        for (auto & qw : level)
        {
            if (final_[qw.first]) ret.push_back(qw.second);
            if (len == max_len) continue;
            for (std::size_t a = 0; a < k(); ++a)
            {
                int p = next(qw.first, static_cast< int >(a));
                if (!live[p]) continue;
                Word_type w = qw.second;
                w.push_back(syms_[a]);
                next_level.emplace_back(p, std::move(w));
            }
        }
        level.swap(next_level);
    }
    return ret;
}

template < typename Symbol, typename State >
std::string DFA< Symbol, State >::str() const
{
    using automata_detail::str;
    using automata_detail::pad;

    std::vector< State > Q = automata_detail::sorted< State >(Q_);
    std::vector< std::string > qs;
    std::size_t w0 = 1;
    for (const State & q : Q) { qs.push_back(str(q)); w0 = std::max(w0, qs.back().size()); }

    std::vector< std::vector< std::string > > cells(Q.size());
    std::vector< std::size_t > widths;
    for (const Symbol & a : syms_) widths.push_back(str(a).size());
    for (std::size_t i = 0; i < Q.size(); ++i)
        for (std::size_t a = 0; a < syms_.size(); ++a)
        {
            cells[i].push_back(str(states_[next(state_index_.at(Q[i]),
                                                static_cast< int >(a))]));
            widths[a] = std::max(widths[a], cells[i][a].size());
        }

    std::string s;
    s += "Sigma: " + std::to_string(Sigma_) + "\n";
    s += "Q:     " + std::to_string(Q_) + "\n";
    s += "q0:    " + str(q0_) + "\n";
    s += "F:     " + std::to_string(F_) + "\n";
    s += "delta:\n";
    s += "      " + pad("", w0);
    for (std::size_t a = 0; a < syms_.size(); ++a)
        s += "  " + pad(str(syms_[a]), widths[a]);
    s = automata_detail::rtrim(s) + "\n";
    for (std::size_t i = 0; i < Q.size(); ++i)
    {
        int qi = state_index_.at(Q[i]);
        std::string mark = std::string(qi == start_ ? "->" : "  ")
                           + (final_[qi] ? "*" : " ");
        s += "  " + mark + " " + pad(qs[i], w0);
        for (std::size_t a = 0; a < syms_.size(); ++a)
            s += "  " + pad(cells[i][a], widths[a]);
        s = automata_detail::rtrim(s) + "\n";
    }
    return s;
}

template < typename Symbol, typename State >
std::string to_string(const DFA< Symbol, State > & M)
{
    return M.str();
}

template < typename Symbol, typename State >
std::ostream & operator<<(std::ostream & out, const DFA< Symbol, State > & M)
{
    return out << M.str();
}

#include "NFA.h"

#endif
