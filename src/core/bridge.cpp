#include "bridge.h"
#include "grammar.h"
#include "layout.h"
#include "shorthand.h"

#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace core
{
namespace
{
    typedef std::string Str;
    typedef std::vector< Str > Word;
    typedef ::DFA< Str, Str > Dfa;
    typedef ::NFA< Str, Str > Nfa;
    typedef ::PDA< Str, Str, Str > Pda;
    typedef ::TM< Str, Str > Tm;

    std::unordered_set< Str > to_set(const Word & v)
    {
        return std::unordered_set< Str >(v.begin(), v.end());
    }

    void require_runnable(const Machine & m)
    {
        for (const Problem & p : validate(m))
            if (p.fatal) throw std::invalid_argument(p.text);
    }

    const Str & name(const Machine & m, int id) { return m.state(id)->name; }

    std::unordered_set< Str > state_names(const Machine & m, bool only_accepting)
    {
        std::unordered_set< Str > Q;
        for (const State & s : m.states)
            if (!only_accepting || s.accepting) Q.insert(s.name);
        return Q;
    }

    Str trap_name(const Machine & m)
    {
        Str s = "trap";
        while (m.state_named(s)) s += "'";
        return s;
    }

    //-------------------------------------------------------------------------
    // Machine -> library
    //-------------------------------------------------------------------------
    // The library wants delta to be total, so missing moves go to an extra
    // state called trap_name(m).  It is only added if it is needed.
    Dfa to_dfa(const Machine & m, bool * trapped = nullptr)
    {
        const Word Sigma = input_alphabet(m);
        const Str trap = trap_name(m);
        std::unordered_set< Str > Q = state_names(m, false);
        Dfa::Delta_type delta;
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules) delta[{name(m, e.from), r.read}] = name(m, e.to);

        bool need_trap = false;
        for (const State & s : m.states)
            for (const Str & a : Sigma)
                need_trap = delta.emplace(Dfa::Key_type(s.name, a), trap).second || need_trap;
        if (need_trap)
        {
            Q.insert(trap);
            for (const Str & a : Sigma) delta[{trap, a}] = trap;
        }
        if (trapped) *trapped = need_trap;
        return Dfa(to_set(Sigma), Q, name(m, m.start), state_names(m, true), delta);
    }

    Nfa to_nfa(const Machine & m)
    {
        Nfa::Delta_type delta;
        Nfa::Epsilon_type eps;
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules)
                if (r.read.empty()) eps[name(m, e.from)].insert(name(m, e.to));
                else delta[{name(m, e.from), r.read}].insert(name(m, e.to));
        return Nfa(to_set(input_alphabet(m)), state_names(m, false), name(m, m.start),
                   state_names(m, true), delta, eps);
    }

    Pda to_pda(const Machine & m)
    {
        const Word Gamma = work_alphabet(m);
        Pda::Delta_type delta;
        Pda::Epsilon_type eps;
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules)
            {
                // The library always pops one symbol.  A move that leaves the
                // stack alone becomes "pop X, push it back" for every X.
                Word pops = r.pop.empty() ? Gamma : Word{r.pop};
                for (const Str & X : pops)
                {
                    Word push = r.push;
                    if (r.pop.empty()) push.push_back(X);
                    Pda::Move_type move(name(m, e.to), push);
                    if (r.read.empty()) eps[{name(m, e.from), X}].insert(move);
                    else delta[{name(m, e.from), r.read, X}].insert(move);
                }
            }
        return Pda(to_set(input_alphabet(m)), to_set(Gamma), state_names(m, false),
                   name(m, m.start), m.bottom, state_names(m, true), delta, eps,
                   m.empty_stack ? Pda::EMPTY_STACK : Pda::FINAL_STATE);
    }

    Tm to_tm(const Machine & m)
    {
        Tm::Delta_type delta;
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules)
                delta[{name(m, e.from), r.read}]
                    = Tm::Action_type(name(m, e.to), r.write,
                                      r.move == 'L' ? Tm::L : r.move == 'R' ? Tm::R : Tm::N);
        return Tm(to_set(input_alphabet(m)), to_set(work_alphabet(m)), state_names(m, false),
                  name(m, m.start), m.blank, state_names(m, true), delta);
    }

    //-------------------------------------------------------------------------
    // Library -> Machine
    //-------------------------------------------------------------------------
    // States of the result are numbered breadth-first from the start state.
    // name_of turns a library state into text; if some name would be too long
    // to draw or is used twice, all states are called q0, q1, ... instead and
    // the report says which is which.
    template < typename Q, typename Succ, typename Name >
    Conversion collect(Kind kind, const std::unordered_set< Str > & Sigma,
                       const std::unordered_set< Q > & states, const Q & start,
                       const std::unordered_set< Q > & F, Succ successors, Name name_of)
    {
        if (states.size() > MAX_STATES)
            throw std::runtime_error("The result has " + std::to_string(states.size())
                                     + " states, which is too many to draw.");
        std::vector< Q > order{start};
        std::unordered_map< Q, int > id{{start, 0}};
        Machine m;
        m.kind = kind;

        auto visit = [&](const Q & q)
        {
            auto it = id.emplace(q, int(order.size()));
            if (it.second) order.push_back(q);
            return it.first->second;
        };
        std::vector< Q > rest = automata_detail::sorted< Q >(states);
        for (std::size_t i = 0, r = 0;; ++i)
        {
            while (i == order.size() && r < rest.size()) visit(rest[r++]);
            if (i == order.size()) break;
            const Q q = order[i];
            successors(q, [&](const Str & a, const Q & p)
            {
                int from = int(i), to = visit(p);
                if (!m.edge(from, to)) m.edges.push_back({from, to, {}});
                Rule rule;
                rule.read = a;
                m.edge(from, to)->rules.push_back(rule);
            });
        }

        // keep only the symbols that cannot be read off the edges
        const Word used = input_alphabet(m);
        for (const Str & a : automata_detail::sorted< Str >(Sigma))
            if (!is_member(a, used)) m.alphabet.push_back(a);

        std::vector< Str > names;
        bool rename = false;
        for (const Q & q : order)
        {
            names.push_back(name_of(q));
            rename = rename || code_points(names.back()).size() > 16;
        }
        rename = rename || to_set(names).size() != names.size();

        Conversion c;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            Str q = "q" + std::to_string(i);
            if (rename) c.report += q + " = " + names[i] + "\n";
            m.add_state(0, 0, F.count(order[i]) > 0, rename ? q : names[i]);
        }
        auto_layout(m);
        c.machine = m;
        return c;
    }

    template < typename Q, typename Name >
    Conversion from_dfa(const ::DFA< Str, Q > & M, Name name_of)
    {
        const Word Sigma = automata_detail::sorted< Str >(M.Sigma());
        return collect(Kind::DFA, M.Sigma(), M.Q(), M.q0(), M.F(),
                       [&](const Q & q, auto emit)
                       { for (const Str & a : Sigma) emit(a, M.delta(q, a)); },
                       name_of);
    }

    template < typename Q, typename Name >
    Conversion from_nfa(const ::NFA< Str, Q > & N, Name name_of)
    {
        const Word Sigma = automata_detail::sorted< Str >(N.Sigma());
        return collect(Kind::NFA, N.Sigma(), N.Q(), N.q0(), N.F(),
                       [&](const Q & q, auto emit)
                       {
                           for (const Str & a : Sigma)
                               for (const Q & p : automata_detail::sorted< Q >(N.delta(q, a)))
                                   emit(a, p);
                           auto it = N.epsilon().find(q);
                           if (it != N.epsilon().end())
                               for (const Q & p : automata_detail::sorted< Q >(it->second))
                                   emit("", p);
                       },
                       name_of);
    }

    // The subset construction can blow up exponentially: count the subsets
    // first and give up early instead of freezing the app.
    template < typename Q >
    void check_subsets(const ::NFA< Str, Q > & N, std::size_t limit)
    {
        typedef std::unordered_set< Q > Set;
        std::unordered_set< Set > seen{N.eclose(N.q0())};
        std::vector< Set > work(seen.begin(), seen.end());
        while (!work.empty())
        {
            Set S = work.back(); work.pop_back();
            for (const Str & a : N.Sigma())
            {
                Set T = N.delta_hat(S, Word{a});
                if (!seen.insert(T).second) continue;
                if (seen.size() > limit)
                    throw std::runtime_error("The subset construction needs more than "
                                             + std::to_string(limit)
                                             + " states, which is too many to draw.");
                work.push_back(T);
            }
        }
    }

    // The empty set is a word because many fonts have no good ∅.
    Str set_text(const std::unordered_set< Str > & S)
    {
        return S.empty() ? "Null" : std::to_string(S);
    }

    Str states_text(const Machine & m, const std::vector< int > & ids)
    {
        std::unordered_set< Str > S;
        for (int id : ids) S.insert(name(m, id));
        return set_text(S);
    }

    //-------------------------------------------------------------------------
    // Traces
    //-------------------------------------------------------------------------
    int rule_reading(const Edge & e, const Str & a)
    {
        for (std::size_t r = 0; r < e.rules.size(); ++r)
            if (e.rules[r].read == a) return int(r);
        return -1;
    }

    Trace run_dfa(const Machine & m, const Word & w)
    {
        bool trapped = false;
        const Dfa M = to_dfa(m, &trapped);
        Trace t;
        t.verdict = M(w) ? Verdict::ACCEPTED : Verdict::REJECTED;
        int prev = -1;
        for (const Dfa::ID_type & id : M.IDs(w))
        {
            Step s;
            s.consumed = int(w.size() - id.second.size());
            const Str a = s.consumed > 0 ? w[s.consumed - 1] : "";
            const State * q = m.state_named(id.first);
            if (!q)                                     // the hidden trap state
            {
                s.state = "stuck";
                s.move = "no move on " + a;
                t.steps.push_back(s);
                t.summary = name(m, prev) + " has no move on " + a + ".";
                return t;
            }
            s.active = {q->id};
            s.state = q->name;
            if (prev >= 0)
            {
                s.fired.push_back({prev, q->id, rule_reading(*m.edge(prev, q->id), a)});
                s.move = "read " + a;
            }
            prev = q->id;
            t.steps.push_back(s);
        }
        t.summary = "The input ends in " + name(m, prev) + ", which is "
                    + (t.verdict == Verdict::ACCEPTED ? "an accepting state." : "not accepting.");
        return t;
    }

    Trace run_nfa(const Machine & m, const Word & w)
    {
        const Nfa N = to_nfa(m);
        Trace t;
        t.verdict = N(w) ? Verdict::ACCEPTED : Verdict::REJECTED;
        for (const Nfa::ID_type & id : N.IDs(w))
        {
            Step s;
            s.consumed = int(w.size() - id.second.size());
            s.state = set_text(id.first);
            for (const State & q : m.states)
                if (id.first.count(q.name)) s.active.push_back(q.id);

            std::set< int > now(s.active.begin(), s.active.end()), before;
            Str a;
            if (!t.steps.empty())
            {
                before.insert(t.steps.back().active.begin(), t.steps.back().active.end());
                a = w[s.consumed - 1];
                s.move = "read " + a;
            }
            bool used_eps = false;
            for (const Edge & e : m.edges)
                for (std::size_t r = 0; r < e.rules.size(); ++r)
                {
                    const Str & read = e.rules[r].read;
                    bool fired = read.empty() ? now.count(e.from) > 0
                                              : (read == a && before.count(e.from) > 0);
                    if (fired) s.fired.push_back({e.from, e.to, int(r)});
                    used_eps = used_eps || (fired && read.empty());
                }
            if (used_eps) s.move += (s.move.empty() ? "" : ", then ") + EPSILON + "-moves";
            t.steps.push_back(s);
        }
        const Step & last = t.steps.back();
        if (t.verdict == Verdict::ACCEPTED)
            t.summary = last.state + " contains an accepting state.";
        else if (last.active.empty())
            t.summary = "Every branch is stuck after reading "
                        + word_text(Word(w.begin(), w.begin() + last.consumed)) + ".";
        else
            t.summary = last.state + " contains no accepting state.";
        return t;
    }

    // Turn every step of an NFA's trace into one step per move.  A symbol
    // stays unread until every state has had its turn.
    void split_moves(const Machine & m, Trace & t)
    {
        std::vector< Step > steps;
        for (std::size_t i = 0; i < t.steps.size(); ++i)
        {
            const Step & whole = t.steps[i];
            std::vector< int > reached, waiting;
            auto show = [&](const Str & move, const Fired * f)
            {
                Step s;
                if (f)
                {
                    s.fired.push_back(*f);
                    if (is_member(f->to, reached)) s.move = move + " (already there)";
                    else reached.push_back(f->to);
                }
                if (s.move.empty()) s.move = move;
                s.active = reached;
                s.waiting = waiting;
                s.consumed = i > 0 ? whole.consumed - 1 : 0;
                s.state = waiting.empty() ? states_text(m, reached)
                          : (reached.empty() ? "" : states_text(m, reached) + ", ")
                                + "waiting: " + states_text(m, waiting);
                steps.push_back(s);
            };
            auto rule = [&](const Fired & f) -> const Rule &
            { return m.edge(f.from, f.to)->rules[f.rule]; };

            if (i == 0)
            {
                reached.push_back(m.start);
                show("", nullptr);
            }
            else
            {
                const Str a = t.input[whole.consumed - 1];
                waiting = t.steps[i - 1].active;
                while (!waiting.empty())
                {
                    const int q = waiting.front();
                    std::vector< Fired > moves;
                    for (const Fired & f : whole.fired)
                        if (f.from == q && !rule(f).read.empty()) moves.push_back(f);
                    for (std::size_t k = 0; k < moves.size(); ++k)
                    {
                        if (k + 1 == moves.size()) waiting.erase(waiting.begin());
                        show(name(m, q) + " reads " + a + " → " + name(m, moves[k].to), &moves[k]);
                    }
                    if (!moves.empty()) continue;
                    waiting.erase(waiting.begin());
                    show(name(m, q) + " has no move on " + a, nullptr);
                }
                steps.back().consumed = whole.consumed;
            }
            for (std::size_t k = 0; k < reached.size(); ++k)    // grows
                for (const Fired & f : whole.fired)
                    if (f.from == reached[k] && rule(f).read.empty())
                    {
                        show(name(m, f.from) + " reads " + EPSILON + " → " + name(m, f.to), &f);
                        steps.back().consumed = whole.consumed;
                    }
        }
        t.steps = steps;
    }

    // Does rule r take (stack, unread symbol or "") to stack2?
    bool pda_result(const Rule & r, const Word & stack, Word & stack2)
    {
        if (stack.empty()) return false;                // no moves on an empty stack
        if (!r.pop.empty() && stack[0] != r.pop) return false;
        stack2 = r.push;
        stack2.insert(stack2.end(), stack.begin() + (r.pop.empty() ? 0 : 1), stack.end());
        return true;
    }

    // For rejected inputs: the run that reads the most input, found by a
    // bounded breadth-first search.
    std::vector< Pda::ID_type > furthest_run(const Machine & m, const Word & w)
    {
        typedef std::tuple< int, int, Word > Config;    // (state id, position, stack)
        std::vector< Config > configs{Config(m.start, 0, Word{m.bottom})};
        std::vector< int > parent{-1};
        std::unordered_set< Config > seen(configs.begin(), configs.end());
        std::size_t best = 0, volume = 0;               // stack symbols stored
        for (std::size_t t = 0; t < configs.size() && configs.size() < 20000 && volume < 500000; ++t)
        {
            const Config c = configs[t];
            const std::size_t pos = std::get< 1 >(c);
            if (std::get< 1 >(c) > std::get< 1 >(configs[best])) best = t;
            for (const Edge & e : m.edges)
            {
                if (e.from != std::get< 0 >(c)) continue;
                for (const Rule & r : e.rules)
                {
                    if (!r.read.empty() && (pos == w.size() || w[pos] != r.read)) continue;
                    Word stack2;
                    if (!pda_result(r, std::get< 2 >(c), stack2)) continue;
                    Config d(e.to, int(pos) + (r.read.empty() ? 0 : 1), stack2);
                    if (!seen.insert(d).second) continue;
                    volume += stack2.size();
                    configs.push_back(d);
                    parent.push_back(int(t));
                }
            }
        }
        std::vector< Pda::ID_type > ids;
        for (int t = int(best); t >= 0; t = parent[t])
            ids.emplace_back(name(m, std::get< 0 >(configs[t])),
                             Word(w.begin() + std::get< 1 >(configs[t]), w.end()),
                             std::get< 2 >(configs[t]));
        std::reverse(ids.begin(), ids.end());
        return ids;
    }

    Trace run_pda(const Machine & m, const Word & w)
    {
        const Pda P = to_pda(m);
        Trace t;
        const bool accepted = P(w);
        t.verdict = accepted ? Verdict::ACCEPTED : Verdict::REJECTED;
        std::vector< Pda::ID_type > ids;
        if (accepted)
        {
            t.summary = m.empty_stack ? "The run below empties the stack."
                                      : "The run below ends in an accepting state.";
            try { ids = P.IDs(w, 100000); }
            catch (const std::runtime_error &)
            {
                t.summary = "The accepting run is too deep to search for, so there are no steps to show.";
            }
        }
        else
        {
            ids = furthest_run(m, w);
            t.summary = "No run accepts. These steps show the run that reads the most input.";
        }
        for (const Pda::ID_type & id : ids)
        {
            Step s;
            const State * q = m.state_named(std::get< 0 >(id));
            s.active = {q->id};
            s.state = q->name;
            s.consumed = int(w.size() - std::get< 1 >(id).size());
            s.stack = std::get< 2 >(id);
            if (!t.steps.empty())
            {
                const Step & p = t.steps.back();
                const Str a = s.consumed > p.consumed ? w[p.consumed] : "";
                if (const Edge * e = m.edge(p.active[0], q->id))
                    for (std::size_t r = 0; r < e->rules.size() && s.fired.empty(); ++r)
                    {
                        Word stack2;
                        if (e->rules[r].read == a && pda_result(e->rules[r], p.stack, stack2)
                            && stack2 == s.stack)
                        {
                            s.fired.push_back({e->from, e->to, int(r)});
                            s.move = rule_text(Kind::PDA, e->rules[r]);
                        }
                    }
            }
            t.steps.push_back(s);
        }
        return t;
    }

    // Every run at once: step k has the configurations after k moves.  Runs
    // that meet in the same configuration are only followed once.
    Trace run_pda_branches(const Machine & m, const Word & w)
    {
        Trace t;
        t.verdict = to_pda(m)(w) ? Verdict::ACCEPTED : Verdict::REJECTED;

        typedef std::tuple< int, int, Word > Config;    // (state id, position, stack)
        std::unordered_set< Config > seen{Config(m.start, 0, Word{m.bottom})};
        std::size_t volume = 0;                         // stack symbols stored
        Branch first;
        first.state = m.start;
        first.stack = {m.bottom};
        std::vector< Branch > now{first};
        std::vector< Fired > fired;
        bool accepted = false, all = true;
        while (!now.empty() && !accepted && all)
        {
            Step s;
            s.fired = fired;
            fired.clear();
            std::vector< Branch > next;
            for (Branch & b : now)
            {
                const bool read_all = b.consumed == int(w.size());
                if (read_all && (m.empty_stack ? b.stack.empty() : m.state(b.state)->accepting))
                    b.end = Branch::ACCEPTS;
                accepted = accepted || b.end == Branch::ACCEPTS;
                if (!is_member(b.state, s.active)) s.active.push_back(b.state);
                if (!s.move.empty() && !b.move.empty()) s.move += "; ";
                s.move += b.move;
                s.consumed = std::max(s.consumed, b.consumed);
            }
            for (Branch & b : now)
            {
                if (b.end == Branch::ACCEPTS) continue;
                const bool read_all = b.consumed == int(w.size());
                b.end = read_all ? Branch::REJECTS : Branch::STUCK;
                for (const Edge & e : m.edges)
                    for (std::size_t r = 0; r < e.rules.size(); ++r)
                    {
                        const Rule & rule = e.rules[r];
                        Branch c;
                        if (e.from != b.state || (!rule.read.empty() && (read_all || w[b.consumed] != rule.read))
                            || !pda_result(rule, b.stack, c.stack)) continue;
                        if (b.end != Branch::GOES_ON) b.end = Branch::REPEATS;
                        c.state = e.to;
                        c.consumed = b.consumed + (rule.read.empty() ? 0 : 1);
                        if (!seen.insert(Config(c.state, c.consumed, c.stack)).second) continue;
                        b.end = Branch::GOES_ON;
                        c.move = name(m, e.from) + ": " + rule_text(Kind::PDA, rule);
                        volume += c.stack.size();
                        next.push_back(c);
                        const Fired f{e.from, e.to, int(r)};
                        if (std::none_of(fired.begin(), fired.end(), [&](const Fired & g)
                                         { return g.from == f.from && g.to == f.to && g.rule == f.rule; }))
                            fired.push_back(f);
                    }
            }
            s.state = states_text(m, s.active);
            s.branches = now;
            t.steps.push_back(s);
            all = seen.size() < 20000 && volume < 500000;
            now = next;
        }

        const Str n = std::to_string(t.steps.size() - 1);
        if (accepted)
            t.summary = "A branch accepts after " + n + (n == "1" ? " move." : " moves.");
        else if (now.empty())
            t.summary = "Every branch ends without accepting.";
        else
            t.summary = Str(t.verdict == Verdict::ACCEPTED ? "A branch accepts" : "No branch accepts")
                        + ". There are too many moves to show them all; these are the first " + n + ".";
        return t;
    }

    Trace run_tm(const Machine & m, const Word & w)
    {
        const Tm M = to_tm(m);
        Trace t;
        const Tm::Result result = M.run(w, TM_MAX_STEPS);
        t.verdict = result == Tm::ACCEPT ? Verdict::ACCEPTED
                    : result == Tm::REJECT ? Verdict::REJECTED : Verdict::UNDECIDED;

        // The library's IDs have the tape split at the head and trimmed, so
        // the cell numbers are recovered by following the head.
        long head = 0;
        for (const Tm::ID_type & id : M.IDs(w, TM_SHOWN_STEPS))
        {
            Step s;
            const State * q = m.state_named(std::get< 1 >(id));
            s.active = {q->id};
            s.state = q->name;
            if (!t.steps.empty())
            {
                const Step & p = t.steps.back();
                const Str read = p.tape[p.head - p.origin];
                const Edge * e = m.edge(p.active[0], q->id);
                for (std::size_t r = 0; r < e->rules.size(); ++r)
                    if (e->rules[r].read == read)
                    {
                        s.fired.push_back({e->from, e->to, int(r)});
                        s.move = rule_text(Kind::TM, e->rules[r]);
                        head += e->rules[r].move == 'L' ? -1 : e->rules[r].move == 'R' ? 1 : 0;
                    }
            }
            s.head = head;
            s.tape = std::get< 0 >(id);
            s.origin = head - long(s.tape.size());
            s.tape.insert(s.tape.end(), std::get< 2 >(id).begin(), std::get< 2 >(id).end());
            t.steps.push_back(s);
        }

        const Step & last = t.steps.back();
        const bool truncated = t.steps.size() > TM_SHOWN_STEPS;
        if (t.verdict == Verdict::UNDECIDED)
            t.summary = "Still running after " + std::to_string(TM_MAX_STEPS)
                        + " steps. It may never halt.";
        else
        {
            t.output = word_text(M.output(w, TM_MAX_STEPS));
            t.summary = t.verdict == Verdict::ACCEPTED ? "The machine halted in an accepting state."
                        : truncated ? "The machine halted in a state that is not accepting."
                        : last.state + " has no move on "
                              + last.tape[last.head - last.origin] + ".";
        }
        if (truncated)
            t.summary += " Only the first " + std::to_string(TM_SHOWN_STEPS) + " steps are shown.";
        return t;
    }
}

Trace run(const Machine & m, const Str & input, View view)
{
    require_runnable(m);
    const Word Sigma = input_alphabet(m);
    const Word w = parse_word(input, Sigma);
    Trace t;
    t.input = w;
    for (const Str & a : w)
        if (!is_member(a, to_set(Sigma)))
        {
            t.summary = a + " is not in the input alphabet {" + join(Sigma, ", ") + "}.";
            if (m.kind == Kind::TM && a == m.blank)
                t.summary = a + " is the blank symbol. To use it in the input, choose another blank under Settings.";
            return t;
        }
    if (m.kind == Kind::PDA && w.size() > MAX_WORD)
        throw std::invalid_argument("The input is limited to " + std::to_string(MAX_WORD) + " symbols here.");
    switch (m.kind)
    {
        case Kind::DFA: t = run_dfa(m, w); break;
        case Kind::NFA: t = run_nfa(m, w); break;
        case Kind::PDA: t = view == View::ALL_BRANCHES ? run_pda_branches(m, w) : run_pda(m, w); break;
        case Kind::TM:  t = run_tm(m, w); break;
    }
    t.input = w;
    if (m.kind == Kind::NFA && view == View::SINGLE_MOVES) split_moves(m, t);
    return t;
}

Str definition(const Machine & m)
{
    require_runnable(m);
    auto with_words = [](const Str & text, const Dfa & M)
    {
        // raise the length until there is something to show
        std::vector< Word > words;
        double count = 1;
        for (std::size_t len = 0; words.size() < 12 && len <= 12 && count < 5000; ++len)
        {
            words = M.accepted_words(len);
            count *= std::max< double >(1, double(M.Sigma().size()));
        }
        if (words.size() > 12) words.resize(12);
        Word shown;
        for (const Word & w : words)
            shown.push_back((shown.size() % 6 == 0 && !shown.empty() ? "\n  " : "") + word_text(w));
        return text + "\nShortest accepted words:\n  "
               + (shown.empty() ? Str(M.is_empty() ? "none, the language is empty" : "none found")
                                : join(shown, ", ")) + "\n";
    };
    switch (m.kind)
    {
        case Kind::DFA:
        {
            const Dfa M = to_dfa(m);
            return with_words(M.str(), M);
        }
        case Kind::NFA:
        {
            const Nfa N = to_nfa(m);
            Str text = N.str();                         // the column "eps" is the last one
            const std::size_t eps = text.find("eps\n", text.find("delta:"));
            if (eps != Str::npos) text.replace(eps, 3, EPSILON);
            try { check_subsets(N, MAX_STATES); }
            catch (const std::runtime_error &) { return text; }
            return with_words(text, N.to_DFA().map_states(
                [](const std::unordered_set< Str > & S) { return std::to_string(S); }));
        }
        case Kind::PDA: return to_pda(m).str();
        case Kind::TM:  return to_tm(m).str();
    }
    return "";
}

//-----------------------------------------------------------------------------
// Conversions
//-----------------------------------------------------------------------------
Conversion dfa_to_nfa(const Machine & m)
{
    require_runnable(m);
    Conversion c{m, "Every DFA is already an NFA, so the picture is unchanged."};
    c.machine.kind = Kind::NFA;
    return c;
}

Conversion nfa_to_dfa(const Machine & m)
{
    require_runnable(m);
    const Nfa N = to_nfa(m);
    check_subsets(N, MAX_STATES);
    Conversion c = from_dfa(N.to_DFA(), set_text);
    c.machine.description = m.description;
    c.report = "Subset construction: " + std::to_string(m.states.size()) + " NFA states became "
               + std::to_string(c.machine.states.size()) + " DFA states.\n" + c.report;
    return c;
}

Conversion minimize(const Machine & m)
{
    require_runnable(m);
    const Dfa M = to_dfa(m);
    Conversion c = from_dfa(M.minimize(), [](const std::unordered_set< Str > & S)
                            { return S.size() == 1 ? *S.begin() : std::to_string(S); });
    c.machine.description = m.description;
    c.report = "Minimized: " + std::to_string(M.size()) + " states became "
               + std::to_string(c.machine.states.size()) + ".\n" + c.report;
    return c;
}

Conversion complete(const Machine & m)
{
    require_runnable(m);
    bool trapped = false;
    to_dfa(m, &trapped);
    Conversion c{m, "The DFA already has every move."};
    if (!trapped) return c;

    Machine & r = c.machine;
    double x = 0, y = 0;
    for (const State & s : r.states)
    {
        x += s.x / double(r.states.size());
        y = std::max(y, s.y + 150);
    }
    std::set< std::pair< int, Str > > have;
    for (const Edge & e : m.edges)
        for (const Rule & rule : e.rules) have.insert({e.from, rule.read});
    const int trap = r.add_state(x, y, false, trap_name(m));
    for (const State & s : r.states)
        for (const Str & a : input_alphabet(m))
        {
            if (have.count({s.id, a})) continue;
            if (!r.edge(s.id, trap)) r.edges.push_back({s.id, trap, {}});
            Rule rule;
            rule.read = a;
            r.edge(s.id, trap)->rules.push_back(rule);
        }
    c.report = "Added the state " + r.state(trap)->name + " for the missing moves.";
    return c;
}

Conversion complement(const Machine & m)
{
    Conversion c = complete(m);
    const Dfa C = to_dfa(c.machine).complement();
    for (State & s : c.machine.states) s.accepting = C.F().count(s.name) > 0;
    c.report = "Accepting and non-accepting states were swapped.";
    const Str opposite = "The opposite of this machine:\n";
    Str & text = c.machine.description;
    if (text.compare(0, opposite.size(), opposite) == 0) text.erase(0, opposite.size());
    else if (!text.empty()) text = opposite + text;
    return c;
}

Conversion renumber(const Machine & m)
{
    Conversion c{m, ""};
    std::vector< int > order;
    std::set< int > seen;
    auto visit = [&](int q) { if (seen.insert(q).second) order.push_back(q); };
    if (m.state(m.start)) visit(m.start);
    std::size_t rest = 0;
    for (std::size_t i = 0;; ++i)
    {
        while (i == order.size() && rest < m.states.size()) visit(m.states[rest++].id);
        if (i == order.size()) break;
        for (const Edge & e : m.edges) if (e.from == order[i]) visit(e.to);
    }
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        const Str q = "q" + std::to_string(i);
        if (name(m, order[i]) != q) c.report += q + " = " + name(m, order[i]) + "\n";
        c.machine.state(order[i])->name = q;
    }
    if (c.report.empty()) c.report = "The states already have these names.";
    return c;
}

Str fa_to_regex(const Machine & m)
{
    require_runnable(m);
    if (m.states.size() > 25)
        throw std::runtime_error("State elimination on more than 25 states gives an unreadable "
                                 "expression. Try minimizing the DFA first.");
    const ::Regex< Str > r = m.kind == Kind::DFA ? to_dfa(m).to_NFA().to_regex()
                                                 : to_nfa(m).to_regex();
    if (r.size() > 20000)
        throw std::runtime_error("The regular expression has " + std::to_string(r.size())
                                 + " parts, which is too long to show.");
    return regex_text(r.str(), true);
}

Conversion regex_to_nfa(const Str & text, bool shorthand)
{
    const auto N = shorthand ? shorthand_nfa(text) : Rx::parse(library_regex(text)).to_NFA();
    Conversion c = from_nfa(N, [](int q) { return "q" + std::to_string(q); });
    c.report = "Thompson's construction: " + std::to_string(c.machine.states.size()) + " states.";
    return c;
}

Conversion regex_to_dfa(const Str & text, bool shorthand)
{
    const auto N = shorthand ? shorthand_nfa(text) : Rx::parse(library_regex(text)).to_NFA();
    check_subsets(N, 2000);
    Conversion c = from_dfa(N.to_DFA().minimize().renumber(),
                            [](int q) { return "q" + std::to_string(q); });
    c.report = "Minimal DFA: " + std::to_string(c.machine.states.size()) + " states.";
    return c;
}

Conversion grammar_to_pda(const Str & text, bool spaced)
{
    const auto P = ::CFG< Str >::from_string(library_grammar(text, spaced)).to_PDA();
    Conversion c;
    Machine & m = c.machine;
    m.kind = Kind::PDA;
    m.bottom = P.Z0();
    m.empty_stack = P.mode() == ::PDA< Str, int, Str >::EMPTY_STACK;
    const int q = m.add_state(0, 0, false, "q");
    Edge e{q, q, {}};
    std::vector< Rule > expand, match;
    for (const auto & kv : P.epsilon())
        for (const auto & move : kv.second)
        {
            Rule r;
            r.pop = kv.first.second;
            r.push = move.second;
            expand.push_back(r);
        }
    for (const auto & kv : P.delta())
        for (const auto & move : kv.second)
        {
            Rule r;
            r.read = std::get< 1 >(kv.first);
            r.pop = std::get< 2 >(kv.first);
            r.push = move.second;
            match.push_back(r);
        }
    auto by_text = [](const Rule & a, const Rule & b)
    { return rule_text(Kind::PDA, a) < rule_text(Kind::PDA, b); };
    std::sort(expand.begin(), expand.end(), by_text);
    std::sort(match.begin(), match.end(), by_text);
    e.rules = expand;
    e.rules.insert(e.rules.end(), match.begin(), match.end());
    m.edges.push_back(e);
    c.report = "One state, accepting by empty stack. The " + EPSILON + "-moves replace a variable by the "
               "right hand side of a rule; the other moves match a terminal with the input.";
    return c;
}

GrammarText pda_to_grammar(const Machine & m)
{
    typedef Pda::CFG_symbol_type Symbol;
    require_runnable(m);
    const Pda P = to_pda(m);

    // Do not even start if there could be millions of rules: one for every
    // pair of states, for each move that pushes two or more symbols.
    const double n = double(m.states.size());
    double size = 0;
    auto count = [&](const auto & delta)
    {
        for (const auto & kv : delta)
            for (const auto & move : kv.second)
                size += move.second.empty() ? 1 : move.second.size() == 1 ? n : n * n;
    };
    count(P.delta());
    count(P.epsilon());
    const Str hint = " It gets smaller with fewer states, or fewer symbols on the stack.";
    if (size > 200000) throw std::runtime_error("The grammar of this PDA would be too large." + hint);
    const auto G = P.to_CFG();
    if (G.R().size() > MAX_RULES)
        throw std::runtime_error("The grammar of this PDA has " + std::to_string(G.R().size())
                                 + " rules, which is too many to show." + hint);

    std::unordered_set< Str > taken;
    for (const auto & rule : G.R())
        for (const Symbol & x : rule.second)
        {
            if (x.kind != Symbol::TERMINAL) continue;
            const Str & a = *x.terminal;
            if (is_epsilon(a) || a.find_first_of(" \t\r\n;|") != Str::npos || a.find("->") != Str::npos)
                throw std::invalid_argument("The PDA reads the symbol " + a + ", which has another meaning in a "
                                            "grammar. Use a different symbol on the arrows.");
            taken.insert(a);
        }

    // Names of states can have characters that a variable cannot have.
    std::unordered_map< Symbol, Str > names;
    bool several = false, to_final = false, to_state = false;
    auto text_of = [&](const Symbol & x) -> Str
    {
        if (x.kind == Symbol::TERMINAL) return *x.terminal;
        const auto it = names.find(x);
        if (it != names.end()) return it->second;
        several = several || x.stack.size() > 1;
        to_final = to_final || x.kind == Symbol::TO_FINAL;
        to_state = to_state || x.kind == Symbol::TO_STATE;
        Str s = x.str();
        for (std::size_t i = s.find("->"); i != Str::npos; i = s.find("->")) s.replace(i, 2, "_");
        for (char & c : s) if (Str(" \t\r\n;|").find(c) != Str::npos) c = '_';
        while (!taken.insert(s).second) s += "'";
        return names[x] = s;
    };

    GrammarText g;
    for (const auto & rule : G.R())             // one per line: the names are long
    {
        g.text += (g.text.empty() ? "" : "\n") + text_of(rule.first) + " ->";
        for (const Symbol & x : rule.second) g.text += " " + text_of(x);
        if (rule.second.empty()) g.text += " " + TYPED_EPSILON;
    }
    if (g.text.empty())
    {
        g.text = "S -> S";
        g.report = "This PDA does not accept any word, so the grammar must not generate any: S can only be "
                   "replaced by S.";
        return g;
    }
    auto number = [](std::size_t k, const Str & what) { return std::to_string(k) + " " + what + (k == 1 ? "" : "s"); };
    g.report = "Triple construction: " + number(G.V().size(), "variable") + " and " + number(G.R().size(), "rule")
               + ".\n\n" + text_of(G.S()) + " generates the words that the PDA accepts.";
    if (to_state)
        g.report += "\n\n[p,X,q] generates what the PDA can read while it goes from state p to state q and "
                    "removes X from the stack.";
    if (to_final)
        g.report += "\n\n[p,X,*] generates what it can read while it goes from state p to an accepting state "
                    "without removing X. It can replace X by other symbols.";
    if (several)
        g.report += "\n\nWith more symbols, such as [p,X,Y,q], the same for all of them. X is on top.";
    return g;
}
}
