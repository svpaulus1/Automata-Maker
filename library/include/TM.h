//=============================================================================
// TM.h
//
// Deterministic (one tape) Turing machine
//     M = (Sigma, Gamma, Q, q0, B, F, delta)
//     delta[{q, X}] = {p, Y, TM::R}      // write Y, move right, go to p
//
// The machine halts when it enters a final state (accept) or when no move is
// defined (reject).  Because a TM may run forever, every run has a step
// limit; accepts() throws std::runtime_error if the limit is reached.
//
// IDs are written as in HMU:  X1 ... X(i-1) q Xi ... Xn,  represented as the
// tuple (tape left of the head, state, tape from the head on), with blanks
// trimmed from both ends.
//=============================================================================
#ifndef TM_H
#define TM_H

#include "STL_util.h"

#include <deque>
#include <initializer_list>

template < typename Symbol, typename State >
class TM
{
public:
    enum Direction { L, R };
    enum Result { ACCEPT, REJECT, TIMEOUT };

    typedef std::unordered_set< Symbol >                    Sigma_type;
    typedef std::unordered_set< State >                     States_type;
    typedef std::tuple< State, Symbol, Direction >          Action_type;
    typedef std::pair< State, Symbol >                      Key_type;
    typedef std::unordered_map< Key_type, Action_type >     Delta_type;
    typedef std::vector< Symbol >                           Word_type;
    typedef std::tuple< Word_type, State, Word_type >       ID_type;

    TM(const Sigma_type & Sigma,
       const Sigma_type & Gamma,
       const States_type & Q,
       const State & q0,
       const Symbol & B,
       const States_type & F,
       const Delta_type & delta);

    const Sigma_type & Sigma() const { return Sigma_; }
    const Sigma_type & Gamma() const { return Gamma_; }
    const States_type & Q() const { return Q_; }
    const State & q0() const { return q0_; }
    const Symbol & B() const { return B_; }
    const States_type & F() const { return F_; }
    const Delta_type & delta() const { return delta_; }

    // Run on w for at most max_steps moves.
    template < typename Word >
    Result run(const Word & w, std::size_t max_steps = 1000000) const;

    template < typename Word >
    bool accepts(const Word & w, std::size_t max_steps = 1000000) const;

    template < typename Word >
    bool operator()(const Word & w) const { return accepts(w); }

    bool operator()(std::initializer_list< Symbol > w) const { return accepts(w); }

    // The sequence of IDs (at most max_steps moves).
    template < typename Word >
    std::vector< ID_type > IDs(const Word & w, std::size_t max_steps = 10000) const;

    // Tape contents (blanks trimmed) after the machine halts; for machines
    // that compute functions.  Throws std::runtime_error on timeout.
    template < typename Word >
    Word_type output(const Word & w, std::size_t max_steps = 1000000) const;

    // "X1 X2 q X3" style text for an ID
    static std::string ID_str(const ID_type & id);

    std::string str() const;

    friend std::string to_string(Direction d) { return d == L ? "L" : "R"; }

private:
    struct Config
    {
        std::deque< Symbol > tape;
        std::size_t head;
        State q;
    };

    template < typename Word >
    Config start_config(const Word & w) const;
    bool step(Config & c) const;           // false if no move
    ID_type id(const Config & c) const;

    Sigma_type  Sigma_, Gamma_;
    States_type Q_;
    State       q0_;
    Symbol      B_;
    States_type F_;
    Delta_type  delta_;
};

template < typename Symbol, typename State >
TM< Symbol, State >::TM(const Sigma_type & Sigma, const Sigma_type & Gamma,
                        const States_type & Q, const State & q0,
                        const Symbol & B, const States_type & F,
                        const Delta_type & delta)
    : Sigma_(Sigma), Gamma_(Gamma), Q_(Q), q0_(q0), B_(B), F_(F), delta_(delta)
{
    using automata_detail::str;
    if (!is_subset(Sigma_, Gamma_))
        throw std::invalid_argument("TM: Sigma is not a subset of Gamma");
    if (!is_member(B_, Gamma_))
        throw std::invalid_argument("TM: the blank " + str(B_) + " is not in Gamma");
    if (is_member(B_, Sigma_))
        throw std::invalid_argument("TM: the blank " + str(B_) + " is in Sigma");
    if (!is_member(q0_, Q_))
        throw std::invalid_argument("TM: q0 = " + str(q0_) + " is not in Q");
    if (!is_subset(F_, Q_))
        throw std::invalid_argument("TM: F is not a subset of Q");
    for (const auto & kv : delta_)
    {
        std::string where = "TM: delta(" + str(kv.first.first) + ", "
                            + str(kv.first.second) + ")";
        if (!is_member(kv.first.first, Q_) || !is_member(std::get< 0 >(kv.second), Q_))
            throw std::invalid_argument(where + ": state not in Q");
        if (!is_member(kv.first.second, Gamma_) || !is_member(std::get< 1 >(kv.second), Gamma_))
            throw std::invalid_argument(where + ": symbol not in Gamma");
    }
}

template < typename Symbol, typename State >
template < typename Word >
typename TM< Symbol, State >::Config
TM< Symbol, State >::start_config(const Word & w) const
{
    Config c{std::deque< Symbol >(std::begin(w), std::end(w)), 0, q0_};
    for (const Symbol & a : c.tape)
        if (!is_member(a, Sigma_))
            throw std::invalid_argument("TM: input symbol "
                                        + automata_detail::str(a)
                                        + " is not in Sigma");
    if (c.tape.empty()) c.tape.push_back(B_);
    return c;
}

template < typename Symbol, typename State >
bool TM< Symbol, State >::step(Config & c) const
{
    auto it = delta_.find(Key_type(c.q, c.tape[c.head]));
    if (it == delta_.end()) return false;
    c.q = std::get< 0 >(it->second);
    c.tape[c.head] = std::get< 1 >(it->second);
    if (std::get< 2 >(it->second) == R)
    {
        if (++c.head == c.tape.size()) c.tape.push_back(B_);
    }
    else
    {
        if (c.head == 0) c.tape.push_front(B_);
        else --c.head;
    }
    return true;
}

template < typename Symbol, typename State >
typename TM< Symbol, State >::ID_type TM< Symbol, State >::id(const Config & c) const
{
    std::size_t b = 0, e = c.tape.size();
    while (b < c.head && c.tape[b] == B_) ++b;
    while (e > c.head + 1 && c.tape[e - 1] == B_) --e;
    Word_type left(c.tape.begin() + b, c.tape.begin() + c.head);
    Word_type right(c.tape.begin() + c.head, c.tape.begin() + e);
    return ID_type(left, c.q, right);
}

template < typename Symbol, typename State >
template < typename Word >
typename TM< Symbol, State >::Result
TM< Symbol, State >::run(const Word & w, std::size_t max_steps) const
{
    Config c = start_config(w);
    for (std::size_t steps = 0;; ++steps)
    {
        if (is_member(c.q, F_)) return ACCEPT;
        if (steps == max_steps) return TIMEOUT;
        if (!step(c)) return REJECT;
    }
}

template < typename Symbol, typename State >
template < typename Word >
bool TM< Symbol, State >::accepts(const Word & w, std::size_t max_steps) const
{
    Result r = run(w, max_steps);
    if (r == TIMEOUT)
        throw std::runtime_error("TM::accepts: no decision after "
                                 + std::to_string(max_steps) + " steps");
    return r == ACCEPT;
}

template < typename Symbol, typename State >
template < typename Word >
std::vector< typename TM< Symbol, State >::ID_type >
TM< Symbol, State >::IDs(const Word & w, std::size_t max_steps) const
{
    Config c = start_config(w);
    std::vector< ID_type > ret{id(c)};
    for (std::size_t steps = 0; steps < max_steps && !is_member(c.q, F_); ++steps)
    {
        if (!step(c)) break;
        ret.push_back(id(c));
    }
    return ret;
}

template < typename Symbol, typename State >
template < typename Word >
typename TM< Symbol, State >::Word_type
TM< Symbol, State >::output(const Word & w, std::size_t max_steps) const
{
    Config c = start_config(w);
    for (std::size_t steps = 0;; ++steps)
    {
        if (is_member(c.q, F_)) break;
        if (steps == max_steps)
            throw std::runtime_error("TM::output: no halt after "
                                     + std::to_string(max_steps) + " steps");
        if (!step(c)) break;
    }
    std::size_t b = 0, e = c.tape.size();
    while (b < e && c.tape[b] == B_) ++b;
    while (e > b && c.tape[e - 1] == B_) --e;
    return Word_type(c.tape.begin() + b, c.tape.begin() + e);
}

template < typename Symbol, typename State >
std::string TM< Symbol, State >::ID_str(const ID_type & id)
{
    std::string s;
    for (const Symbol & X : std::get< 0 >(id)) s += automata_detail::str(X) + " ";
    s += automata_detail::str(std::get< 1 >(id));
    for (const Symbol & X : std::get< 2 >(id)) s += " " + automata_detail::str(X);
    return s;
}

template < typename Symbol, typename State >
std::string TM< Symbol, State >::str() const
{
    using automata_detail::str;
    std::string s;
    s += "Sigma: " + std::to_string(Sigma_) + "\n";
    s += "Gamma: " + std::to_string(Gamma_) + "\n";
    s += "Q:     " + std::to_string(Q_) + "\n";
    s += "q0:    " + str(q0_) + "\n";
    s += "B:     " + str(B_) + "\n";
    s += "F:     " + std::to_string(F_) + "\n";
    std::vector< std::string > lines;
    for (const auto & kv : delta_)
        lines.push_back("delta(" + str(kv.first.first) + ", " + str(kv.first.second)
                        + ") = (" + str(std::get< 0 >(kv.second)) + ", "
                        + str(std::get< 1 >(kv.second)) + ", "
                        + to_string(std::get< 2 >(kv.second)) + ")");
    std::sort(lines.begin(), lines.end());
    for (const auto & line : lines) s += "  " + line + "\n";
    return s;
}

template < typename Symbol, typename State >
std::string to_string(const TM< Symbol, State > & M) { return M.str(); }

template < typename Symbol, typename State >
std::ostream & operator<<(std::ostream & out, const TM< Symbol, State > & M)
{
    return out << M.str();
}

#endif
