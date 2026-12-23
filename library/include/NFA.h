//=============================================================================
// NFA.h
//
// Nondeterministic finite automaton with epsilon moves
//     N = (Sigma, Q, q0, F, delta, epsilon)
// where delta maps (q, a) to a set of states and epsilon maps q to the set
// of states reachable from q by one epsilon move.  Both maps may omit keys
// (a missing key means the empty set).  The epsilon map is optional.
//
//     NFA< S_t, Q_t >::Delta_type delta;     // unordered_map< pair<Q,S>, set<Q> >
//     NFA< S_t, Q_t >::Epsilon_type eps;     // unordered_map< Q, set<Q> >
//     delta[{q0, a}] = {q0, q1};
//     eps[q1] = {q2};
//     NFA< S_t, Q_t > N(Sigma, Q, q0, F, delta, eps);
//     N(w)
//
// Operations: union, concatenation, Kleene star (results have states of type
// std::pair< int, Q > where the int tags which machine a state came from),
// subset construction (NFA -> DFA), state elimination (NFA -> Regex).
//=============================================================================
#ifndef NFA_H
#define NFA_H

#include "STL_util.h"

#include <initializer_list>
#include <map>
#include <set>

template < typename Symbol, typename State > class DFA;
template < typename Symbol > class Regex;

template < typename Symbol, typename State >
class NFA
{
public:
    typedef Symbol                                          symbol_type;
    typedef State                                           state_type;
    typedef std::unordered_set< Symbol >                    Sigma_type;
    typedef std::unordered_set< State >                     States_type;
    typedef std::pair< State, Symbol >                      Key_type;
    typedef std::unordered_map< Key_type, States_type >     Delta_type;
    typedef std::unordered_map< State, States_type >        Epsilon_type;
    typedef std::vector< Symbol >                           Word_type;
    typedef std::pair< States_type, Word_type >             ID_type;

    // Checks that q0 is in Q, F is a subset of Q, and that delta and epsilon
    // only mention states in Q and symbols in Sigma.  Throws
    // std::invalid_argument otherwise.
    NFA(const Sigma_type & Sigma,
        const States_type & Q,
        const State & q0,
        const States_type & F,
        const Delta_type & delta,
        const Epsilon_type & epsilon = Epsilon_type());

    //-------------------------------------------------------------------------
    // The tuple
    //-------------------------------------------------------------------------
    const Sigma_type & Sigma() const { return Sigma_; }
    const States_type & Q() const { return Q_; }
    const State & q0() const { return q0_; }
    const States_type & F() const { return F_; }
    const Delta_type & delta() const { return delta_; }
    const Epsilon_type & epsilon() const { return epsilon_; }
    std::size_t size() const { return states_.size(); }

    //-------------------------------------------------------------------------
    // Transition function, epsilon closure, extended transition function
    //-------------------------------------------------------------------------
    States_type delta(const State & q, const Symbol & a) const;
    States_type eclose(const State & q) const;
    States_type eclose(const States_type & S) const;

    template < typename Word >
    States_type delta_hat(const States_type & S, const Word & w) const;

    //-------------------------------------------------------------------------
    // Acceptance (simulates the set of current states)
    //-------------------------------------------------------------------------
    template < typename Word >
    bool accepts(const Word & w) const;

    template < typename Word >
    bool operator()(const Word & w) const { return accepts(w); }

    bool operator()(std::initializer_list< Symbol > w) const
    {
        return accepts(w);
    }

    // The computation on w: ID = (set of current states, remaining input).
    // Stops early if the set of states becomes empty or a symbol is not in
    // Sigma.
    template < typename Word >
    std::vector< ID_type > IDs(const Word & w) const;

    //-------------------------------------------------------------------------
    // Closure operations.  The states of the result are pairs (tag, q):
    // tag 1 for states of *this, tag 2 for states of N, and tag 0 for a new
    // state.
    //-------------------------------------------------------------------------
    NFA< Symbol, std::pair< int, State > > union_(const NFA & N) const;
    NFA< Symbol, std::pair< int, State > > concatenation(const NFA & N) const;
    NFA< Symbol, std::pair< int, State > > star() const;

    NFA< Symbol, std::pair< int, State > > operator|(const NFA & N) const
    {
        return union_(N);
    }

    NFA< Symbol, std::pair< int, State > > operator+(const NFA & N) const
    {
        return concatenation(N);
    }

    //-------------------------------------------------------------------------
    // Conversions
    //-------------------------------------------------------------------------
    // Subset construction.  Only subsets reachable from eclose(q0) are
    // constructed; the empty set appears (as a dead state) if it is needed.
    DFA< Symbol, std::unordered_set< State > > to_DFA() const;

    // State elimination.
    Regex< Symbol > to_regex() const;

    // States renamed 0, 1, 2, ... in breadth-first order from q0.
    // States that are not reachable from q0 are dropped.
    NFA< Symbol, int > renumber() const;

    // Rename every state q to f(q).  f must be one-to-one on Q.
    template < typename Func >
    auto map_states(Func f) const
        -> NFA< Symbol, std::decay_t< decltype(f(std::declval< const State & >())) > >;

    std::string str() const;

private:
    template < typename S2, typename Q2 > friend class NFA;
    template < typename S2, typename Q2 > friend class DFA;

    std::size_t k() const { return syms_.size(); }
    const std::vector< int > & next(int q, int a) const
    {
        return trans_[q * syms_.size() + a];
    }
    void close_(std::vector< int > & S, std::vector< char > & mark) const;
    std::vector< int > reachable_indices() const;

    Sigma_type   Sigma_;
    States_type  Q_;
    State        q0_;
    States_type  F_;
    Delta_type   delta_;
    Epsilon_type epsilon_;

    std::vector< Symbol >               syms_;
    std::unordered_map< Symbol, int >   sym_index_;
    std::vector< State >                states_;
    std::unordered_map< State, int >    state_index_;
    std::vector< std::vector< int > >   trans_;   // trans_[q * k + a]
    std::vector< std::vector< int > >   eps_;     // eps_[q]
    std::vector< char >                 final_;
    int                                 start_;
};

//=============================================================================
// Implementation
//=============================================================================
template < typename Symbol, typename State >
NFA< Symbol, State >::NFA(const Sigma_type & Sigma,
                          const States_type & Q,
                          const State & q0,
                          const States_type & F,
                          const Delta_type & delta,
                          const Epsilon_type & epsilon)
    : Sigma_(Sigma), Q_(Q), q0_(q0), F_(F), delta_(delta), epsilon_(epsilon)
{
    using automata_detail::str;

    if (!is_member(q0_, Q_))
        throw std::invalid_argument("NFA: q0 = " + str(q0_) + " is not in Q");
    for (const State & f : F_)
        if (!is_member(f, Q_))
            throw std::invalid_argument("NFA: F is not a subset of Q ("
                                        + str(f) + " is not in Q)");

    syms_ = automata_detail::sorted< Symbol >(Sigma_);
    for (std::size_t i = 0; i < syms_.size(); ++i)
        sym_index_[syms_[i]] = static_cast< int >(i);

    states_.assign(Q_.begin(), Q_.end());
    state_index_.reserve(states_.size());
    for (std::size_t i = 0; i < states_.size(); ++i)
        state_index_[states_[i]] = static_cast< int >(i);

    auto index_of = [&](const State & q, const std::string & where) -> int
    {
        auto it = state_index_.find(q);
        if (it == state_index_.end())
            throw std::invalid_argument("NFA: " + where + ": " + str(q)
                                        + " is not in Q");
        return it->second;
    };

    trans_.assign(states_.size() * syms_.size(), std::vector< int >());
    for (const auto & kv : delta_)
    {
        const State & q = kv.first.first;
        const Symbol & a = kv.first.second;
        std::string where = "delta(" + str(q) + ", " + str(a) + ")";
        int qi = index_of(q, where);
        auto ai = sym_index_.find(a);
        if (ai == sym_index_.end())
            throw std::invalid_argument("NFA: " + where + ": " + str(a)
                                        + " is not in Sigma");
        auto & dest = trans_[qi * syms_.size() + ai->second];
        for (const State & p : kv.second) dest.push_back(index_of(p, where));
    }

    eps_.assign(states_.size(), std::vector< int >());
    for (const auto & kv : epsilon_)
    {
        std::string where = "epsilon(" + str(kv.first) + ")";
        int qi = index_of(kv.first, where);
        for (const State & p : kv.second) eps_[qi].push_back(index_of(p, where));
    }

    final_.assign(states_.size(), 0);
    for (const State & f : F_) final_[state_index_[f]] = 1;
    start_ = state_index_[q0_];
}

// Extend S (whose members are marked) to its epsilon closure.
template < typename Symbol, typename State >
void NFA< Symbol, State >::close_(std::vector< int > & S,
                                  std::vector< char > & mark) const
{
    for (std::size_t i = 0; i < S.size(); ++i)
        for (int p : eps_[S[i]])
            if (!mark[p]) { mark[p] = 1; S.push_back(p); }
}

template < typename Symbol, typename State >
typename NFA< Symbol, State >::States_type
NFA< Symbol, State >::delta(const State & q, const Symbol & a) const
{
    auto it = delta_.find(Key_type(q, a));
    return it == delta_.end() ? States_type() : it->second;
}

template < typename Symbol, typename State >
typename NFA< Symbol, State >::States_type
NFA< Symbol, State >::eclose(const States_type & S) const
{
    std::vector< char > mark(states_.size(), 0);
    std::vector< int > v;
    for (const State & q : S)
    {
        auto it = state_index_.find(q);
        if (it == state_index_.end())
            throw std::out_of_range("NFA::eclose: " + automata_detail::str(q)
                                    + " is not in Q");
        if (!mark[it->second]) { mark[it->second] = 1; v.push_back(it->second); }
    }
    close_(v, mark);
    States_type ret;
    for (int i : v) ret.insert(states_[i]);
    return ret;
}

template < typename Symbol, typename State >
typename NFA< Symbol, State >::States_type
NFA< Symbol, State >::eclose(const State & q) const
{
    return eclose(States_type{q});
}

template < typename Symbol, typename State >
template < typename Word >
typename NFA< Symbol, State >::States_type
NFA< Symbol, State >::delta_hat(const States_type & S, const Word & w) const
{
    States_type cur = eclose(S);
    for (const auto & a : w)
    {
        auto ai = sym_index_.find(a);
        if (ai == sym_index_.end())
            throw std::out_of_range("NFA::delta_hat: " + automata_detail::str(a)
                                    + " is not in Sigma");
        std::vector< char > mark(states_.size(), 0);
        std::vector< int > v;
        for (const State & q : cur)
            for (int p : next(state_index_.at(q), ai->second))
                if (!mark[p]) { mark[p] = 1; v.push_back(p); }
        close_(v, mark);
        cur.clear();
        for (int i : v) cur.insert(states_[i]);
    }
    return cur;
}

template < typename Symbol, typename State >
template < typename Word >
bool NFA< Symbol, State >::accepts(const Word & w) const
{
    const std::size_t n = states_.size();
    std::vector< char > mark(n, 0);
    std::vector< int > cur{start_}, nxt;
    mark[start_] = 1;
    close_(cur, mark);
    for (const auto & a : w)
    {
        auto ai = sym_index_.find(a);
        if (ai == sym_index_.end()) return false;
        for (int q : cur) mark[q] = 0;
        nxt.clear();
        for (int q : cur)
            for (int p : next(q, ai->second))
                if (!mark[p]) { mark[p] = 1; nxt.push_back(p); }
        close_(nxt, mark);
        cur.swap(nxt);
        if (cur.empty()) return false;
    }
    for (int q : cur)
        if (final_[q]) return true;
    return false;
}

template < typename Symbol, typename State >
template < typename Word >
std::vector< typename NFA< Symbol, State >::ID_type >
NFA< Symbol, State >::IDs(const Word & w) const
{
    Word_type rest = automata_detail::to_vector< Symbol >(w);
    std::vector< ID_type > ret;
    States_type cur = eclose(q0_);
    ret.emplace_back(cur, rest);
    for (std::size_t i = 0; i < rest.size() && !cur.empty(); ++i)
    {
        if (sym_index_.find(rest[i]) == sym_index_.end()) break;
        cur = delta_hat(cur, Word_type{rest[i]});
        ret.emplace_back(cur, Word_type(rest.begin() + i + 1, rest.end()));
    }
    return ret;
}

//-----------------------------------------------------------------------------
// Closure operations
//-----------------------------------------------------------------------------
namespace automata_detail
{
    // Copy the transitions of N into (delta, eps) with every state q
    // renamed (tag, q).
    template < typename Symbol, typename State, typename D, typename E >
    void tag_copy(const NFA< Symbol, State > & N, int tag, D & delta, E & eps,
                  std::unordered_set< std::pair< int, State > > & Q)
    {
        typedef std::pair< int, State > P;
        for (const State & q : N.Q()) Q.insert(P(tag, q));
        for (const auto & kv : N.delta())
        {
            auto & dest = delta[{P(tag, kv.first.first), kv.first.second}];
            for (const State & p : kv.second) dest.insert(P(tag, p));
        }
        for (const auto & kv : N.epsilon())
        {
            auto & dest = eps[P(tag, kv.first)];
            for (const State & p : kv.second) dest.insert(P(tag, p));
        }
    }
}

template < typename Symbol, typename State >
NFA< Symbol, std::pair< int, State > >
NFA< Symbol, State >::union_(const NFA & N) const
{
    typedef std::pair< int, State > P;
    typedef NFA< Symbol, P > Result;
    typename Result::States_type Q, F;
    typename Result::Delta_type delta;
    typename Result::Epsilon_type eps;
    automata_detail::tag_copy(*this, 1, delta, eps, Q);
    automata_detail::tag_copy(N, 2, delta, eps, Q);
    P s(0, q0_);                                       // new start state
    Q.insert(s);
    eps[s] = {P(1, q0_), P(2, N.q0())};
    for (const State & f : F_) F.insert(P(1, f));
    for (const State & f : N.F()) F.insert(P(2, f));
    return Result(Sigma_ | N.Sigma(), Q, s, F, delta, eps);
}

template < typename Symbol, typename State >
NFA< Symbol, std::pair< int, State > >
NFA< Symbol, State >::concatenation(const NFA & N) const
{
    typedef std::pair< int, State > P;
    typedef NFA< Symbol, P > Result;
    typename Result::States_type Q, F;
    typename Result::Delta_type delta;
    typename Result::Epsilon_type eps;
    automata_detail::tag_copy(*this, 1, delta, eps, Q);
    automata_detail::tag_copy(N, 2, delta, eps, Q);
    for (const State & f : F_) eps[P(1, f)].insert(P(2, N.q0()));
    for (const State & f : N.F()) F.insert(P(2, f));
    return Result(Sigma_ | N.Sigma(), Q, P(1, q0_), F, delta, eps);
}

template < typename Symbol, typename State >
NFA< Symbol, std::pair< int, State > > NFA< Symbol, State >::star() const
{
    typedef std::pair< int, State > P;
    typedef NFA< Symbol, P > Result;
    typename Result::States_type Q, F;
    typename Result::Delta_type delta;
    typename Result::Epsilon_type eps;
    automata_detail::tag_copy(*this, 1, delta, eps, Q);
    P s(0, q0_);                                       // new accepting start
    Q.insert(s);
    F.insert(s);
    eps[s].insert(P(1, q0_));
    for (const State & f : F_)
    {
        F.insert(P(1, f));
        eps[P(1, f)].insert(P(1, q0_));
    }
    return Result(Sigma_, Q, s, F, delta, eps);
}

//-----------------------------------------------------------------------------
// Subset construction
//-----------------------------------------------------------------------------
template < typename Symbol, typename State >
DFA< Symbol, std::unordered_set< State > > NFA< Symbol, State >::to_DFA() const
{
    typedef std::unordered_set< State > Set;
    typedef DFA< Symbol, Set > Result;
    typedef std::vector< int > Key;                   // sorted state indices

    const std::size_t n = states_.size();
    std::unordered_map< Key, int > id;
    std::vector< Key > subsets;
    std::vector< char > mark(n, 0);

    auto intern = [&](std::vector< int > & v) -> int
    {
        for (int q : v) mark[q] = 0;
        std::sort(v.begin(), v.end());
        auto it = id.find(v);
        if (it != id.end()) return it->second;
        int i = static_cast< int >(subsets.size());
        id.emplace(v, i);
        subsets.push_back(v);
        return i;
    };

    std::vector< int > s{start_};
    mark[start_] = 1;
    close_(s, mark);
    intern(s);

    std::vector< std::vector< int > > dtrans;          // dtrans[i][a]
    for (std::size_t i = 0; i < subsets.size(); ++i)
    {
        dtrans.emplace_back(k());
        for (std::size_t a = 0; a < k(); ++a)
        {
            std::vector< int > v;
            for (int q : subsets[i])
                for (int p : next(q, static_cast< int >(a)))
                    if (!mark[p]) { mark[p] = 1; v.push_back(p); }
            close_(v, mark);
            dtrans[i][a] = intern(v);
        }
    }

    std::vector< Set > sets(subsets.size());
    typename Result::States_type Q, F;
    for (std::size_t i = 0; i < subsets.size(); ++i)
    {
        bool accepting = false;
        for (int q : subsets[i])
        {
            sets[i].insert(states_[q]);
            accepting = accepting || final_[q];
        }
        Q.insert(sets[i]);
        if (accepting) F.insert(sets[i]);
    }
    typename Result::Delta_type delta;
    for (std::size_t i = 0; i < subsets.size(); ++i)
        for (std::size_t a = 0; a < k(); ++a)
            delta[{sets[i], syms_[a]}] = sets[dtrans[i][a]];
    return Result(Sigma_, Q, sets[0], F, delta);
}

//-----------------------------------------------------------------------------
// State elimination
//
// Add a new start state s and a new final state f, then remove the original
// states one at a time.  Removing k replaces every path i -> k -> j by the
// edge i -> j labeled  R(i,k) R(k,k)* R(k,j)  (united with the old label of
// i -> j).  The state with the fewest (in-edges x out-edges) is eliminated
// first, which tends to give shorter expressions.
//-----------------------------------------------------------------------------
template < typename Symbol, typename State >
Regex< Symbol > NFA< Symbol, State >::to_regex() const
{
    typedef Regex< Symbol > R;
    const int n = static_cast< int >(states_.size());

    // useful states: reachable from q0 and co-reachable to F
    std::vector< char > reach(n, 0), coreach(n, 0);
    std::vector< std::vector< int > > back(n);
    {
        std::vector< int > stack{start_};
        reach[start_] = 1;
        while (!stack.empty())
        {
            int q = stack.back(); stack.pop_back();
            auto visit = [&](int p)
            {
                back[p].push_back(q);
                if (!reach[p]) { reach[p] = 1; stack.push_back(p); }
            };
            for (std::size_t a = 0; a < k(); ++a)
                for (int p : next(q, static_cast< int >(a))) visit(p);
            for (int p : eps_[q]) visit(p);
        }
        for (int q = 0; q < n; ++q)
            if (reach[q] && final_[q]) { coreach[q] = 1; stack.push_back(q); }
        while (!stack.empty())
        {
            int p = stack.back(); stack.pop_back();
            for (int q : back[p])
                if (!coreach[q]) { coreach[q] = 1; stack.push_back(q); }
        }
    }
    if (!coreach[start_]) return R::empty();

    const int s = n, f = n + 1;
    std::vector< std::map< int, R > > out(n + 2);
    std::vector< std::set< int > > in(n + 2);
    auto add = [&](int i, int j, const R & r)
    {
        auto it = out[i].find(j);
        if (it == out[i].end())
        {
            out[i].emplace(j, r);
            in[j].insert(i);
        }
        else
        {
            it->second = it->second | r;
        }
    };

    add(s, start_, R::epsilon());
    for (int q = 0; q < n; ++q)
    {
        if (!coreach[q]) continue;
        if (final_[q]) add(q, f, R::epsilon());
        for (std::size_t a = 0; a < k(); ++a)
            for (int p : next(q, static_cast< int >(a)))
                if (coreach[p]) add(q, p, R::symbol(syms_[a]));
        for (int p : eps_[q])
            if (coreach[p]) add(q, p, R::epsilon());
    }

    std::set< int > remaining;
    for (int q = 0; q < n; ++q)
        if (coreach[q]) remaining.insert(q);

    while (!remaining.empty())
    {
        // pick the state with the smallest (in-degree x out-degree)
        int best = -1;
        std::size_t best_cost = 0;
        for (int q : remaining)
        {
            std::size_t din = in[q].size() - in[q].count(q);
            std::size_t dout = out[q].size() - out[q].count(q);
            std::size_t cost = din * dout;
            if (best < 0 || cost < best_cost) { best = q; best_cost = cost; }
        }
        const int x = best;
        remaining.erase(x);

        auto self = out[x].find(x);
        R loop = (self == out[x].end()) ? R::epsilon() : self->second.star();
        for (int i : in[x])
        {
            if (i == x) continue;
            const R rix = out[i].at(x);
            for (const auto & jr : out[x])
            {
                if (jr.first == x) continue;
                add(i, jr.first, rix + loop + jr.second);
            }
        }
        for (int i : in[x]) if (i != x) out[i].erase(x);
        for (const auto & jr : out[x]) if (jr.first != x) in[jr.first].erase(x);
        out[x].clear();
        in[x].clear();
    }

    auto it = out[s].find(f);
    return it == out[s].end() ? R::empty() : it->second;
}

template < typename Symbol, typename State >
std::vector< int > NFA< Symbol, State >::reachable_indices() const
{
    std::vector< char > seen(states_.size(), 0);
    std::vector< int > order{start_};
    seen[start_] = 1;
    for (std::size_t t = 0; t < order.size(); ++t)
    {
        int q = order[t];
        auto visit = [&](int p)
        {
            if (!seen[p]) { seen[p] = 1; order.push_back(p); }
        };
        for (int p : eps_[q]) visit(p);
        for (std::size_t a = 0; a < k(); ++a)
            for (int p : next(q, static_cast< int >(a))) visit(p);
    }
    return order;
}

template < typename Symbol, typename State >
NFA< Symbol, int > NFA< Symbol, State >::renumber() const
{
    std::vector< int > order = reachable_indices();
    std::vector< int > num(states_.size(), -1);
    for (std::size_t i = 0; i < order.size(); ++i)
        num[order[i]] = static_cast< int >(i);
    typedef NFA< Symbol, int > Result;
    typename Result::States_type Q, F;
    typename Result::Delta_type delta;
    typename Result::Epsilon_type eps;
    for (int q : order)
    {
        Q.insert(num[q]);
        if (final_[q]) F.insert(num[q]);
        for (std::size_t a = 0; a < k(); ++a)
            for (int p : next(q, static_cast< int >(a)))
                delta[{num[q], syms_[a]}].insert(num[p]);
        for (int p : eps_[q]) eps[num[q]].insert(num[p]);
    }
    return Result(Sigma_, Q, 0, F, delta, eps);
}

template < typename Symbol, typename State >
template < typename Func >
auto NFA< Symbol, State >::map_states(Func f) const
    -> NFA< Symbol, std::decay_t< decltype(f(std::declval< const State & >())) > >
{
    typedef std::decay_t< decltype(f(std::declval< const State & >())) > Q2;
    typedef NFA< Symbol, Q2 > Result;
    std::unordered_map< State, Q2 > g;
    typename Result::States_type Q, F;
    for (const State & q : Q_)
    {
        Q2 q2 = f(q);
        g.emplace(q, q2);
        Q.insert(q2);
    }
    if (Q.size() != Q_.size())
        throw std::invalid_argument("NFA::map_states: f is not one-to-one");
    for (const State & q : F_) F.insert(g.at(q));
    typename Result::Delta_type delta;
    typename Result::Epsilon_type eps;
    for (const auto & kv : delta_)
        for (const State & p : kv.second)
            delta[{g.at(kv.first.first), kv.first.second}].insert(g.at(p));
    for (const auto & kv : epsilon_)
        for (const State & p : kv.second)
            eps[g.at(kv.first)].insert(g.at(p));
    return Result(Sigma_, Q, g.at(q0_), F, delta, eps);
}

template < typename Symbol, typename State >
std::string NFA< Symbol, State >::str() const
{
    using automata_detail::str;
    using automata_detail::pad;

    std::vector< State > Q = automata_detail::sorted< State >(Q_);
    bool has_eps = false;
    for (const auto & e : eps_) has_eps = has_eps || !e.empty();

    std::vector< std::string > header;
    for (const Symbol & a : syms_) header.push_back(str(a));
    if (has_eps) header.push_back("eps");

    auto set_str = [&](const std::vector< int > & v)
    {
        States_type S;
        for (int p : v) S.insert(states_[p]);
        return std::to_string(S);
    };

    std::vector< std::string > qs;
    std::size_t w0 = 1;
    for (const State & q : Q) { qs.push_back(str(q)); w0 = std::max(w0, qs.back().size()); }
    std::vector< std::size_t > widths;
    for (const auto & h : header) widths.push_back(h.size());
    std::vector< std::vector< std::string > > cells(Q.size());
    for (std::size_t i = 0; i < Q.size(); ++i)
    {
        int qi = state_index_.at(Q[i]);
        for (std::size_t a = 0; a < syms_.size(); ++a)
            cells[i].push_back(set_str(next(qi, static_cast< int >(a))));
        if (has_eps) cells[i].push_back(set_str(eps_[qi]));
        for (std::size_t c = 0; c < cells[i].size(); ++c)
            widths[c] = std::max(widths[c], cells[i][c].size());
    }

    std::string s;
    s += "Sigma: " + std::to_string(Sigma_) + "\n";
    s += "Q:     " + std::to_string(Q_) + "\n";
    s += "q0:    " + str(q0_) + "\n";
    s += "F:     " + std::to_string(F_) + "\n";
    s += "delta:\n";
    s += "      " + pad("", w0);
    for (std::size_t c = 0; c < header.size(); ++c)
        s += "  " + pad(header[c], widths[c]);
    s = automata_detail::rtrim(s) + "\n";
    for (std::size_t i = 0; i < Q.size(); ++i)
    {
        int qi = state_index_.at(Q[i]);
        std::string mark = std::string(qi == start_ ? "->" : "  ")
                           + (final_[qi] ? "*" : " ");
        s += "  " + mark + " " + pad(qs[i], w0);
        for (std::size_t c = 0; c < cells[i].size(); ++c)
            s += "  " + pad(cells[i][c], widths[c]);
        s = automata_detail::rtrim(s) + "\n";
    }
    return s;
}

template < typename Symbol, typename State >
std::string to_string(const NFA< Symbol, State > & N)
{
    return N.str();
}

template < typename Symbol, typename State >
std::ostream & operator<<(std::ostream & out, const NFA< Symbol, State > & N)
{
    return out << N.str();
}

#include "DFA.h"
#include "Regex.h"

#endif
