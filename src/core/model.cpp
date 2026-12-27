#include "model.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <stdexcept>

namespace core
{
namespace
{
    std::string trim(const std::string & s)
    {
        std::size_t b = s.find_first_not_of(" \t\r\n");
        if (b == std::string::npos) return "";
        std::size_t e = s.find_last_not_of(" \t\r\n");
        return s.substr(b, e - b + 1);
    }

    std::vector< std::string > split_any(const std::string & s, const char * seps)
    {
        std::vector< std::string > parts;
        std::size_t i = 0;
        while (i <= s.size())
        {
            std::size_t j = s.find_first_of(seps, i);
            if (j == std::string::npos) j = s.size();
            std::string p = trim(s.substr(i, j - i));
            if (!p.empty()) parts.push_back(p);
            i = j + 1;
        }
        return parts;
    }

    // Split "left -> right" at the first ->, → or /.
    bool split_arrow(const std::string & s, std::string & left, std::string & right)
    {
        for (const std::string arrow : {"->", "→", "/"})
        {
            std::size_t i = s.find(arrow);
            if (i == std::string::npos) continue;
            left = trim(s.substr(0, i));
            right = trim(s.substr(i + arrow.size()));
            return true;
        }
        return false;
    }

    // Split at the first comma; false if there is none.
    bool split_comma(const std::string & s, std::string & left, std::string & right)
    {
        std::size_t i = s.find(',');
        if (i == std::string::npos) return false;
        left = trim(s.substr(0, i));
        right = trim(s.substr(i + 1));
        return true;
    }

    // The label of an arrow of a DFA or NFA; \, is a symbol, not a separator.
    std::vector< std::string > split_label(const std::string & text)
    {
        std::vector< std::string > parts;
        std::string p;
        for (char c : text + " ")
            if (std::string(", \t\r\n").find(c) == std::string::npos || (c == ',' && p == "\\")) p += c;
            else if (!p.empty())
            {
                parts.push_back(p);
                p.clear();
            }
        return parts;
    }

    // Symbols that have to be typed in another way on an arrow.
    const std::vector< std::pair< std::string, std::string > > & escapes()
    {
        static const std::vector< std::pair< std::string, std::string > > v{
            {"\\,", ","}, {"\\~", "~"}, {"\\\\", "\\"}, {TYPED_SPACE, SPACE}};
        return v;
    }

    bool alnum(const std::string & s) { return s.size() == 1 && std::isalnum(static_cast< unsigned char >(s[0])); }

    // Is b the digit or letter after a?
    bool follows(const std::string & a, const std::string & b) { return alnum(a) && alnum(b) && b[0] == a[0] + 1; }

    // The symbols of "0..9", or nothing if s is not of this form.
    std::vector< std::string > range(const std::string & s)
    {
        for (const std::string dots : {"..", "…"})
        {
            if (s.size() != dots.size() + 2 || s.compare(1, dots.size(), dots) != 0) continue;
            std::vector< std::string > v{s.substr(0, 1)};
            while (v.back()[0] < s.back() && follows(v.back(), std::string(1, char(v.back()[0] + 1))))
                v.push_back(std::string(1, char(v.back()[0] + 1)));
            if (v.size() > 1 && v.back()[0] == s.back()) return v;
        }
        return {};
    }

    void one_symbol(const std::string & s, const std::string & line)
    {
        if (s.empty())
            throw std::invalid_argument("A symbol is missing in \"" + line + "\".");
        if (s.find_first_of(" \t,") != std::string::npos)
            throw std::invalid_argument("\"" + s + "\" should be a single symbol.");
    }

    void add_unique(std::vector< Rule > & rules, const Rule & r)
    {
        if (std::find(rules.begin(), rules.end(), r) == rules.end())
            rules.push_back(r);
    }

    std::vector< std::string > sorted(const std::set< std::string > & s)
    {
        return std::vector< std::string >(s.begin(), s.end());
    }
}

bool is_epsilon(const std::string & s)
{
    return s == EPSILON || s == TYPED_EPSILON || s == "eps" || s == "epsilon";
}

bool State::operator==(const State & s) const
{
    return id == s.id && name == s.name && accepting == s.accepting
           && x == s.x && y == s.y;
}

bool Rule::operator==(const Rule & r) const
{
    return read == r.read && pop == r.pop && push == r.push && write == r.write
           && move == r.move;
}

bool Edge::operator==(const Edge & e) const
{
    return from == e.from && to == e.to && rules == e.rules;
}

bool Machine::operator==(const Machine & m) const
{
    return kind == m.kind && states == m.states && edges == m.edges
           && start == m.start && alphabet == m.alphabet && bottom == m.bottom
           && empty_stack == m.empty_stack && blank == m.blank && description == m.description;
}

const State * Machine::state(int id) const
{
    for (const State & s : states) if (s.id == id) return &s;
    return nullptr;
}

State * Machine::state(int id)
{
    return const_cast< State * >(static_cast< const Machine * >(this)->state(id));
}

const State * Machine::state_named(const std::string & name) const
{
    for (const State & s : states) if (s.name == name) return &s;
    return nullptr;
}

const Edge * Machine::edge(int from, int to) const
{
    for (const Edge & e : edges) if (e.from == from && e.to == to) return &e;
    return nullptr;
}

Edge * Machine::edge(int from, int to)
{
    return const_cast< Edge * >(static_cast< const Machine * >(this)->edge(from, to));
}

std::string Machine::fresh_name() const
{
    for (int i = 0;; ++i)
    {
        std::string name = "q" + std::to_string(i);
        if (!state_named(name)) return name;
    }
}

int Machine::add_state(double x, double y, bool accepting, const std::string & name)
{
    State s;
    for (const State & t : states) s.id = std::max(s.id, t.id);
    ++s.id;
    s.name = name.empty() ? fresh_name() : name;
    s.accepting = accepting;
    s.x = x;
    s.y = y;
    states.push_back(s);
    if (start < 0) start = s.id;            // the first state is the start state
    return s.id;
}

void Machine::remove_state(int id)
{
    states.erase(std::remove_if(states.begin(), states.end(),
                                [&](const State & s) { return s.id == id; }),
                 states.end());
    edges.erase(std::remove_if(edges.begin(), edges.end(),
                               [&](const Edge & e) { return e.from == id || e.to == id; }),
                edges.end());
    if (start == id) start = -1;
}

void Machine::remove_edge(int from, int to)
{
    edges.erase(std::remove_if(edges.begin(), edges.end(),
                               [&](const Edge & e) { return e.from == from && e.to == to; }),
                edges.end());
}

//-----------------------------------------------------------------------------
// Alphabets
//-----------------------------------------------------------------------------
std::vector< std::string > input_alphabet(const Machine & m)
{
    std::set< std::string > s(m.alphabet.begin(), m.alphabet.end());
    if (m.kind == Kind::TM)
    {
        if (s.empty())
            for (const std::string & X : work_alphabet(m)) s.insert(X);
        s.erase(m.blank);
    }
    else
    {
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules)
                if (!r.read.empty()) s.insert(r.read);
    }
    return sorted(s);
}

std::vector< std::string > work_alphabet(const Machine & m)
{
    std::set< std::string > s;
    if (m.kind == Kind::PDA)
    {
        s.insert(m.bottom);
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules)
            {
                if (!r.pop.empty()) s.insert(r.pop);
                s.insert(r.push.begin(), r.push.end());
            }
    }
    if (m.kind == Kind::TM)
    {
        s.insert(m.alphabet.begin(), m.alphabet.end());
        s.insert(m.blank);
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules)
            {
                s.insert(r.read);
                s.insert(r.write);
            }
    }
    return sorted(s);
}

//-----------------------------------------------------------------------------
// Validation
//-----------------------------------------------------------------------------
std::vector< Problem > validate(const Machine & m)
{
    std::vector< Problem > problems;
    auto fatal = [&](const std::string & s) { problems.push_back({s, true}); };
    auto note = [&](const std::string & s) { problems.push_back({s, false}); };

    if (m.states.empty())
    {
        fatal("Add a state to begin: drag one from the toolbar or double-click the canvas.");
        return problems;
    }
    if (!m.state(m.start))
        fatal("No start state. Right-click a state and choose \"Set as start state\".");

    std::set< std::string > names;
    for (const State & s : m.states)
        if (!names.insert(s.name).second)
            fatal("Two states are both named " + s.name + ".");

    if (m.kind == Kind::DFA || m.kind == Kind::TM)
    {
        std::map< std::pair< int, std::string >, int > count;
        for (const Edge & e : m.edges)
            for (const Rule & r : e.rules) ++count[{e.from, r.read}];
        for (const auto & kv : count)
            if (kv.second > 1 && m.state(kv.first.first))
                fatal(m.state(kv.first.first)->name + " has "
                      + std::to_string(kv.second) + " moves on "
                      + (kv.first.second.empty() ? EPSILON : kv.first.second) + ", but this machine is deterministic.");

        if (m.kind == Kind::DFA)
        {
            std::vector< std::string > missing;
            for (const State & s : m.states)
                for (const std::string & a : input_alphabet(m))
                    if (!count.count({s.id, a})) missing.push_back("(" + s.name + ", " + a + ")");
            if (!missing.empty())
            {
                std::size_t n = missing.size();
                if (n > 4) missing.resize(4);
                note("No move for " + join(missing, ", ")
                     + (n > 4 ? " and " + std::to_string(n - 4) + " more" : "")
                     + ". Missing moves go to a hidden trap state.");
            }
        }
    }
    if (m.kind == Kind::TM)
        for (const std::string & a : m.alphabet)
            if (a == m.blank)
                fatal("The blank symbol " + m.blank + " cannot be an input symbol.");

    bool any_accepting = false;
    for (const State & s : m.states) any_accepting = any_accepting || s.accepting;
    if (!any_accepting && !(m.kind == Kind::PDA && m.empty_stack))
        note("No accepting state yet, so every input is rejected.");
    return problems;
}

std::vector< std::string > conflicts(const Machine & m)
{
    struct Move { const Edge * edge; const Rule * rule; };
    std::vector< Move > moves;
    for (const Edge & e : m.edges)
        for (const Rule & r : e.rules) moves.push_back({&e, &r});

    std::vector< std::string > found;
    for (std::size_t i = 0; i < moves.size(); ++i)
        for (std::size_t j = i + 1; j < moves.size(); ++j)
        {
            const Edge & e = *moves[i].edge, & f = *moves[j].edge;
            const Rule & a = *moves[i].rule, & b = *moves[j].rule;
            // Reading nothing is always possible, and so is popping nothing.
            auto meet = [](const std::string & x, const std::string & y)
            { return x.empty() || y.empty() || x == y; };
            if (e.from != f.from || !meet(a.read, b.read) || !meet(a.pop, b.pop)) continue;

            // "a, ~ -> a" and "a, X -> a X" do the same when X is on top.
            const std::string top = a.pop.empty() ? b.pop : a.pop;
            auto result = [&](const Rule & r)
            {
                std::vector< std::string > v = r.push;
                if (r.pop.empty() && !top.empty()) v.push_back(top);
                return v;
            };
            if (e.to == f.to && a.read == b.read && result(a) == result(b)) continue;

            const State * q = m.state(e.from);
            found.push_back((q ? q->name + ": " : "") + rule_text(Kind::PDA, a) + "  or  "
                            + rule_text(Kind::PDA, b));
        }
    return found;
}

//-----------------------------------------------------------------------------
// Text <-> rules
//-----------------------------------------------------------------------------
std::vector< Rule > parse_rules(const Machine & m, const std::string & text)
{
    std::vector< Rule > rules;

    if (m.kind == Kind::DFA || m.kind == Kind::NFA)
    {
        std::vector< std::string > parts = split_label(text);
        if (parts.empty() && m.kind == Kind::NFA) parts.push_back(EPSILON);
        for (const std::string & p : parts)
        {
            if (m.kind == Kind::DFA && is_epsilon(p))
                throw std::invalid_argument("A DFA has to read a symbol in every move. Use the NFA tab for "
                                            + EPSILON + "-moves.");
            std::vector< std::string > symbols = range(p);
            if (symbols.empty()) symbols.push_back(is_epsilon(p) ? "" : p);
            for (const auto & e : escapes()) if (p == e.first) symbols[0] = e.second;
            for (const std::string & a : symbols)
            {
                Rule r;
                r.read = a;
                add_unique(rules, r);
            }
        }
        if (rules.empty())
            throw std::invalid_argument("Type at least one symbol.");
        return rules;
    }

    std::vector< std::string > lines = split_any(text, ";\r\n");
    if (lines.empty()) throw std::invalid_argument("Type at least one move.");

    if (m.kind == Kind::PDA)
    {
        for (const std::string & line : lines)
        {
            Rule r;
            std::string left, right, a, X;
            if (!split_arrow(line, left, right) || !split_comma(left, a, X))
                throw std::invalid_argument("Write a move as  read, pop -> push  (for example "
                                            "a, X -> Y X). Got \"" + line + "\".");
            one_symbol(a, line);
            one_symbol(X, line);
            if (!is_epsilon(a)) r.read = a;
            if (!is_epsilon(X)) r.pop = X;
            if (!is_epsilon(right))
            {
                std::vector< std::string > known = work_alphabet(m);
                known.push_back(r.pop);
                for (std::string s : split_symbols(right, known))
                {
                    if (is_epsilon(s)) continue;
                    if (s.back() == ',') s.pop_back();      // "Y, X" is fine too
                    if (!s.empty()) r.push.push_back(s);
                }
            }
            add_unique(rules, r);
        }
        return rules;
    }

    for (const std::string & line : lines)                   // TM
    {
        Rule r;
        std::string right, Y, dir;
        const std::string usage = "Write a move as  read -> write, L  (or R, or N to stay). Got \""
                                  + line + "\".";
        if (!split_arrow(line, r.read, right)) throw std::invalid_argument(usage);
        if (split_comma(right, Y, dir)) r.write = Y;
        else { dir = right; r.write = r.read; }              // "0 -> R" keeps the 0
        if (dir == "l") dir = "L";
        if (dir == "r") dir = "R";
        if (dir == "n" || dir == "S" || dir == "s") dir = "N";      // neutral, stay
        if (dir != "L" && dir != "R" && dir != "N") throw std::invalid_argument(usage);
        one_symbol(r.read, line);
        one_symbol(r.write, line);
        r.move = dir[0];
        add_unique(rules, r);
    }
    return rules;
}

std::string rule_text(Kind kind, const Rule & r, const std::string & epsilon)
{
    auto text = [&](const std::string & s) { return s.empty() ? epsilon : s; };
    switch (kind)
    {
        case Kind::PDA:
            return text(r.read) + ", " + text(r.pop) + " → " + (r.push.empty() ? epsilon : word_text(r.push));
        case Kind::TM:
            return r.read + " → " + r.write + ", " + r.move;
        default:
            return text(r.read);
    }
}

std::string rules_text(Kind kind, const std::vector< Rule > & rules)
{
    std::vector< std::string > parts;
    if (kind != Kind::DFA && kind != Kind::NFA)
    {
        for (const Rule & r : rules) parts.push_back(rule_text(kind, r, TYPED_EPSILON));
        return join(parts, "\n");
    }
    for (const LabelPart & p : label_parts(rules))
    {
        std::string s = p.text == EPSILON ? TYPED_EPSILON : p.text;
        if (p.first < p.last) s = rules[p.first].read + ".." + rules[p.last].read;
        for (const auto & e : escapes()) if (rules[p.first].read == e.second) s = e.first;
        parts.push_back(s);
    }
    return join(parts, ", ");
}

std::vector< LabelPart > label_parts(const std::vector< Rule > & rules)
{
    std::vector< LabelPart > parts;
    const int n = int(rules.size());
    for (int i = 0; i < n;)
    {
        int last = i;
        while (last + 1 < n && follows(rules[last].read, rules[last + 1].read)) ++last;
        if (last < i + 4) last = i;
        const std::string a = rules[i].read.empty() ? EPSILON : rules[i].read;
        parts.push_back({i, last, last > i ? a + "…" + rules[last].read : a});
        i = last + 1;
    }
    return parts;
}

std::vector< std::string > code_points(const std::string & s)
{
    std::vector< std::string > v;
    for (std::size_t i = 0; i < s.size();)
    {
        std::size_t n = 1;
        while (i + n < s.size() && (static_cast< unsigned char >(s[i + n]) & 0xC0) == 0x80) ++n;
        v.push_back(s.substr(i, n));
        i += n;
    }
    return v;
}

std::vector< std::string > split_symbols(const std::string & text,
                                         const std::vector< std::string > & known)
{
    std::string s = trim(text);
    if (s.find_first_of(" \t\r\n") != std::string::npos) return split_any(s, " \t\r\n");

    std::vector< std::string > v;
    for (std::size_t i = 0; i < s.size();)
    {
        std::string best;
        for (const std::string & k : known)
            if (k.size() > best.size() && s.compare(i, k.size(), k) == 0) best = k;
        if (best.empty()) best = code_points(s.substr(i, 4))[0];
        v.push_back(best);
        i += best.size();
    }
    return v;
}

std::vector< std::string > parse_word(const std::string & text,
                                      const std::vector< std::string > & alphabet)
{
    const std::string s = trim(text);
    if ((s == EPSILON || s == TYPED_EPSILON)
        && std::find(alphabet.begin(), alphabet.end(), s) == alphabet.end()) return {};
    if (std::find(alphabet.begin(), alphabet.end(), SPACE) != alphabet.end())
    {
        std::string visible;
        for (const std::string & c : code_points(text)) visible += c == " " ? SPACE : c;
        return split_symbols(visible, alphabet);
    }
    return split_symbols(s, alphabet);
}

std::string join(const std::vector< std::string > & v, const std::string & sep)
{
    std::string s;
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? sep : "") + v[i];
    return s;
}

std::string word_text(const std::vector< std::string > & w)
{
    if (w.empty()) return EPSILON;
    bool single = true;
    for (const std::string & a : w) single = single && code_points(a).size() == 1;
    return join(w, single ? "" : " ");
}

const char * kind_name(Kind kind)
{
    switch (kind)
    {
        case Kind::DFA: return "DFA";
        case Kind::NFA: return "NFA";
        case Kind::PDA: return "PDA";
        case Kind::TM:  return "TM";
    }
    return "";
}
}
