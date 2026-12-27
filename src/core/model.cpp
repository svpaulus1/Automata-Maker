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
    typedef std::vector< std::string > Symbols;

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

    // Split at commas and white space; \, is a symbol, not a separator.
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

    // Split at the first comma that is not in \, ; false if there is none.
    bool split_comma(const std::string & s, std::string & left, std::string & right)
    {
        for (std::size_t i = s.find(','); i != std::string::npos; i = s.find(',', i + 1))
        {
            left = trim(s.substr(0, i));
            right = trim(s.substr(i + 1));
            if (left != "\\") return true;
        }
        return false;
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

    // What a part of a label stands for: a symbol, or all of a range.  The empty
    // string is the symbol "".
    std::vector< std::string > symbols_of(const std::string & part)
    {
        for (const auto & e : escapes()) if (part == e.first) return {e.second};
        std::vector< std::string > v = range(part);
        if (v.empty()) v.push_back(is_epsilon(part) ? "" : part);
        return v;
    }

    // The same for a place where exactly one part belongs.
    std::vector< std::string > one_part(const std::string & part, const std::string & line)
    {
        if (part.empty()) throw std::invalid_argument("A symbol is missing in \"" + line + "\".");
        if (part.find_first_of(" \t") != std::string::npos)
            throw std::invalid_argument("\"" + part + "\" should be a single symbol.");
        const Symbols v = symbols_of(part);
        if (part.find(',') != std::string::npos && v[0] == part)
            throw std::invalid_argument("\"" + part + "\" should be a single symbol. For the symbol , type \\, instead.");
        return v;
    }

    // The parts of what a PDA pushes: "Y X", "YX" or "a..z X".
    std::vector< std::string > split_push(const std::string & text, const std::vector< std::string > & known)
    {
        std::vector< std::string > parts;
        if (text.find_first_of(" \t") != std::string::npos)
        {
            for (std::string p : split_any(text, " \t"))
            {
                if (p.back() == ',' && p != "\\,") p.pop_back();       // "Y, X" is fine too
                if (!p.empty()) parts.push_back(p);
            }
            return parts;
        }
        for (std::size_t i = 0; i < text.size();)
        {
            std::string best = code_points(text.substr(i, 4))[0];
            for (const std::string & k : known)
                if (k.size() > best.size() && text.compare(i, k.size(), k) == 0) best = k;
            for (std::size_t n : {2, 4, 5})                 // \,  a..z  a…z
                if (best.size() == 1 && i + n <= text.size() && symbols_of(text.substr(i, n)) != Symbols{text.substr(i, n)}
                    && !is_epsilon(text.substr(i, n))) best = text.substr(i, n);
            if (best != ",") parts.push_back(best);
            i += best.size();
        }
        return parts;
    }

    // One move for every symbol of a range.  Several ranges go through their
    // symbols together: a..z, a..z -> ~ reads and pops the same letter.
    std::size_t count_moves(const std::vector< Symbols > & places, const std::string & line)
    {
        std::size_t n = 1;
        for (const Symbols & s : places)
        {
            if (s.size() == 1) continue;
            if (n > 1 && s.size() != n)
                throw std::invalid_argument("In \"" + line + "\", one place stands for " + std::to_string(n)
                                            + " symbols and another one for " + std::to_string(s.size())
                                            + ". They have to be equally many, or just one.");
            n = s.size();
        }
        return n;
    }

    const std::string & nth(const Symbols & s, std::size_t i) { return s[s.size() == 1 ? 0 : i]; }

    void add_unique(std::vector< Rule > & rules, const Rule & r)
    {
        if (std::find(rules.begin(), rules.end(), r) == rules.end())
            rules.push_back(r);
    }

    std::vector< std::string > sorted(const std::set< std::string > & s)
    {
        return std::vector< std::string >(s.begin(), s.end());
    }

    // The symbols of a move in the order in which they are written.
    Symbols places(const Rule & r)
    {
        Symbols v{r.read, r.pop, r.write};
        v.insert(v.end(), r.push.begin(), r.push.end());
        return v;
    }

    // The last of five or more moves in which every place stays the same or
    // goes through digits or letters one by one; first if there are fewer.
    int end_of_range(const std::vector< Rule > & rules, int first)
    {
        const int n = int(rules.size());
        const Symbols a = places(rules[first]);
        std::vector< bool > steps;
        int last = first;
        for (; last + 1 < n && rules[last + 1].move == rules[first].move; ++last)
        {
            const Symbols x = places(rules[last]), y = places(rules[last + 1]);
            if (x.size() != y.size()) break;
            std::vector< bool > now;
            bool fits = true;
            for (std::size_t k = 0; k < x.size(); ++k)
            {
                now.push_back(follows(x[k], y[k]));
                fits = fits && (now[k] || x[k] == y[k]);
            }
            if (!fits || (last > first && now != steps) || std::count(now.begin(), now.end(), true) == 0) break;
            steps = now;
        }
        return last < first + 4 ? first : last;
    }

    // Moves of a Turing machine that write nothing new, or all the same symbol.
    int end_of_list(const std::vector< Rule > & rules, int first)
    {
        bool keep = rules[first].write == rules[first].read, same = true;
        int last = first;
        for (; last + 1 < int(rules.size()); ++last)
        {
            const Rule & r = rules[last + 1];
            const bool k = keep && r.write == r.read, s = same && r.write == rules[first].write;
            if (r.move != rules[first].move || (!k && !s)) break;
            keep = k;
            same = s;
        }
        return last;
    }

    std::vector< Rule > reads(const std::vector< Rule > & rules, int first, int last)
    {
        std::vector< Rule > v(std::size_t(last - first + 1));
        for (int i = first; i <= last; ++i) v[std::size_t(i - first)].read = rules[std::size_t(i)].read;
        return v;
    }

    std::string shown_symbol(const std::string & a) { return a.empty() ? EPSILON : a; }

    std::string typed_symbol(const std::string & a)
    {
        for (const auto & e : escapes()) if (a == e.second) return e.first;
        return a.empty() ? TYPED_EPSILON : a;
    }

    std::string shown_word(const std::vector< std::string > & w, bool spaced) { return join(w, spaced ? " " : ""); }

    // Without spaces only if that is read in the same way again.
    std::string typed_word(const std::vector< std::string > & w, bool spaced)
    {
        for (const std::string & a : w) spaced = spaced || code_points(a).size() > 1 || a == "." || a == "…";
        return shown_word(w, spaced || is_epsilon(join(w, "")));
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
                fatal("The blank symbol " + m.blank + " cannot be an input symbol. Choose another blank "
                      "under Settings.");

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
            for (const std::string & a : symbols_of(p))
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
            std::string left, right, a, X;
            if (!split_arrow(line, left, right) || !split_comma(left, a, X))
                throw std::invalid_argument("Write a move as  read, pop -> push  (for example "
                                            "a, X -> Y X). Got \"" + line + "\".");
            std::vector< Symbols > places{one_part(a, line), one_part(X, line)};
            std::vector< std::string > known = work_alphabet(m);
            known.insert(known.end(), places[1].begin(), places[1].end());
            if (!is_epsilon(right))
                for (const std::string & p : split_push(right, known)) places.push_back(symbols_of(p));
            const std::size_t n = count_moves(places, line);
            for (std::size_t i = 0; i < n; ++i)
            {
                Rule r;
                r.read = nth(places[0], i);
                r.pop = nth(places[1], i);
                for (std::size_t k = 2; k < places.size(); ++k)
                    if (!nth(places[k], i).empty()) r.push.push_back(nth(places[k], i));
                add_unique(rules, r);
            }
        }
        return rules;
    }

    // ~ is a symbol like any other on a tape
    auto on_tape = [](const std::vector< std::string > & parts)
    {
        Symbols v;
        for (const std::string & p : parts)
            for (const std::string & a : symbols_of(p)) v.push_back(a.empty() ? p : a);
        return v;
    };
    for (const std::string & line : lines)                   // TM
    {
        std::string left, right;
        const std::string usage = "Write a move as  read -> write, L  (or R, or N to stay). Got \""
                                  + line + "\".";
        if (!split_arrow(line, left, right)) throw std::invalid_argument(usage);
        std::vector< std::string > parts = split_label(right);
        std::string dir = parts.empty() ? "" : parts.back();
        if (dir == "l") dir = "L";
        if (dir == "r") dir = "R";
        if (dir == "n" || dir == "S" || dir == "s") dir = "N";      // neutral, stay
        if (dir != "L" && dir != "R" && dir != "N") throw std::invalid_argument(usage);
        parts.pop_back();
        const Symbols read = on_tape(split_label(left));
        const Symbols write = parts.empty() ? read : on_tape(parts);    // "0 -> R" keeps the 0
        if (read.empty() || right[0] == ',')
            throw std::invalid_argument("A symbol is missing in \"" + line + "\".");
        if (write.size() > 1 && read.size() == 1)
            throw std::invalid_argument("\"" + line + "\" writes several symbols in one move.");
        count_moves({read, write}, line);
        for (std::size_t i = 0; i < read.size(); ++i)
        {
            Rule r;
            r.read = read[i];
            r.write = nth(write, i);
            r.move = dir[0];
            add_unique(rules, r);
        }
    }
    return rules;
}

const LabelStyle & shown_style()
{
    static const LabelStyle s{shown_symbol, shown_word, "…", "…", " → "};
    return s;
}

std::vector< LabelPart > label_parts(Kind kind, const std::vector< Rule > & rules, const LabelStyle & style)
{
    const std::size_t WIDTH = 24;               // of a list of symbols in front of an arrow
    std::vector< LabelPart > parts;
    const bool list = kind == Kind::DFA || kind == Kind::NFA;
    for (int i = 0; i < int(rules.size()); i = parts.back().last + 1)
    {
        const Rule & a = rules[i];
        if (kind == Kind::TM && end_of_list(rules, i) > i)
        {
            const std::vector< Rule > all = reads(rules, i, end_of_list(rules, i));
            const auto shown = label_parts(Kind::DFA, all), written = label_parts(Kind::DFA, all, style);
            LabelPart part{i, i, ""};
            std::size_t width = 0;
            for (std::size_t k = 0; k < shown.size(); ++k)
            {
                width += code_points(shown[k].text).size() + 2;
                if (k > 0 && width > WIDTH) break;
                part.last = i + shown[k].last;
                part.text += (k > 0 ? ", " : "") + written[k].text;
            }
            if (part.last > i)
            {
                bool keep = true;
                for (int k = i; k <= part.last; ++k) keep = keep && rules[k].read == rules[k].write;
                part.text += style.arrow + (keep ? "" : style.symbol(a.write) + ", ") + a.move;
                parts.push_back(part);
                continue;
            }
        }
        const int last = end_of_range(rules, i);
        const Symbols from = places(a), to = places(rules[last]);
        std::vector< std::string > text;
        bool spaced = false;                    // the symbols of the push
        for (std::size_t k = 3; k < from.size(); ++k)
            spaced = spaced || from[k] != to[k] || code_points(from[k]).size() > 1;
        for (std::size_t k = 0; k < from.size(); ++k)
            text.push_back(style.symbol(from[k])
                           + (from[k] == to[k] ? "" : (list ? style.list_dots : style.dots) + style.symbol(to[k])));
        const std::vector< std::string > push(text.begin() + 3, text.end());
        std::string s = text[0];
        if (kind == Kind::PDA)
            s += ", " + text[1] + style.arrow + (push.empty() ? style.symbol("") : style.word(push, spaced));
        if (kind == Kind::TM) s += style.arrow + text[2] + ", " + a.move;
        parts.push_back({i, last, s});
    }
    return parts;
}

std::string rule_text(Kind kind, const Rule & r) { return label_parts(kind, {r}).at(0).text; }

std::string rules_text(Kind kind, const std::vector< Rule > & rules)
{
    static const LabelStyle typed{typed_symbol, typed_word, "..", "..", " → "};
    std::vector< std::string > parts;
    for (const LabelPart & p : label_parts(kind, rules, typed)) parts.push_back(p.text);
    return join(parts, kind == Kind::DFA || kind == Kind::NFA ? ", " : "\n");
}

std::vector< std::string > parse_alphabet(Kind kind, const std::string & text)
{
    std::vector< std::string > parts = split_label(text), v;
    if (parts.size() == 1 && symbols_of(parts[0]) == Symbols{parts[0]}) parts = code_points(parts[0]);
    for (const std::string & p : parts)
        for (const std::string & a : symbols_of(p))
            if (!a.empty()) v.push_back(a);
            else if (kind == Kind::TM) v.push_back(p);          // ~ is a symbol on a tape
    return v;
}

std::string alphabet_text(const std::vector< std::string > & symbols)
{
    std::vector< Rule > rules(symbols.size());
    for (std::size_t i = 0; i < symbols.size(); ++i) rules[i].read = symbols[i];
    return rules_text(Kind::DFA, rules);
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
