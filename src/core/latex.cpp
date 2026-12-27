#include "latex.h"
#include "layout.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace core
{
namespace
{
    typedef std::string Str;

    const double PIXELS_PER_CM = 50;
    const double PAGE = 17;                     // cm between the margins
    const std::size_t LINE = 22;                // longest line of a label

    bool letter(const Str & c) { return c.size() == 1 && std::isalpha(static_cast< unsigned char >(c[0])); }
    bool digit(const Str & c) { return c.size() == 1 && std::isdigit(static_cast< unsigned char >(c[0])); }

    // Add a piece of math; "\to" and a letter need a space in between.
    void add(Str & s, const Str & piece)
    {
        std::size_t i = s.size();
        while (i > 0 && letter(s.substr(i - 1, 1))) --i;
        if (i > 0 && i < s.size() && s[i - 1] == '\\' && !piece.empty() && letter(piece.substr(0, 1))) s += " ";
        s += piece;
    }

    Str special(const Str & c)
    {
        static const std::map< Str, Str > known{
            {"#", "\\#"}, {"$", "\\$"}, {"%", "\\%"}, {"&", "\\&"}, {"_", "\\_"}, {"{", "\\{"}, {"}", "\\}"},
            {"\\", "\\backslash"}, {"~", "\\sim"}, {"^", "\\mbox{\\^{}}"}, {" ", "\\ "}, {"ε", "\\epsilon"},
            {"∅", "\\emptyset"}, {"→", "\\to"}, {"⊔", "\\sqcup"}, {"␣", "\\sqcup"}, {"□", "\\square"},
            {"•", "\\bullet"}, {"·", "\\cdot"}, {"×", "\\times"}, {"⊢", "\\vdash"}, {"⊣", "\\dashv"},
            {"α", "\\alpha"}, {"β", "\\beta"}, {"γ", "\\gamma"}, {"δ", "\\delta"}, {"ζ", "\\zeta"},
            {"η", "\\eta"}, {"θ", "\\theta"}, {"ι", "\\iota"}, {"κ", "\\kappa"}, {"λ", "\\lambda"},
            {"μ", "\\mu"}, {"ν", "\\nu"}, {"ξ", "\\xi"}, {"π", "\\pi"}, {"ρ", "\\rho"},
            {"σ", "\\sigma"}, {"τ", "\\tau"}, {"φ", "\\varphi"}, {"χ", "\\chi"}, {"ψ", "\\psi"},
            {"ω", "\\omega"}, {"Γ", "\\Gamma"}, {"Δ", "\\Delta"}, {"Θ", "\\Theta"},
            {"Λ", "\\Lambda"}, {"Ξ", "\\Xi"}, {"Π", "\\Pi"}, {"Σ", "\\Sigma"}, {"Φ", "\\Phi"},
            {"Ψ", "\\Psi"}, {"Ω", "\\Omega"}};
        const auto it = known.find(c);
        if (it != known.end()) return it->second;
        if (c.size() > 1) return "\\mbox{" + c + "}";
        // in braces, an operator or bracket gets no space around it
        return Str("+-*=<>|:/,;!?()[]").find(c) != Str::npos ? "{" + c + "}" : c;
    }

    Str number(double x)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, "%.1f", x);
        Str s = buffer;
        if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2);
        return s == "-0" ? "0" : s;
    }

    Str math_or_epsilon(const Str & s) { return latex_math(s.empty() ? EPSILON : s); }

    Str rule_math(Kind kind, const Rule & r)
    {
        Str s = math_or_epsilon(r.read);
        if (kind == Kind::PDA)
        {
            s += ", " + math_or_epsilon(r.pop) + " \\to ";
            if (r.push.empty()) return s + latex_math(EPSILON);
            const bool wide = std::any_of(r.push.begin(), r.push.end(), [](const Str & X)
                                          { return code_points(X).size() > 1; });
            Str word;
            for (const Str & X : r.push)
            {
                if (wide && !word.empty()) word += "\\,";
                add(word, latex_math(X));
            }
            return s + word;
        }
        if (kind == Kind::TM) s += " \\to " + latex_math(r.write) + ", " + r.move;
        return s;
    }

    // The label of an arrow and whether it has several lines.
    Str label(const Machine & m, const Edge & e, bool & lines)
    {
        Str s;
        lines = false;
        std::size_t length = 0;
        const bool list = m.kind == Kind::DFA || m.kind == Kind::NFA;
        std::vector< std::pair< Str, std::size_t > > parts;     // and the length of each
        if (list)
            for (const LabelPart & p : label_parts(e.rules))
                if (p.first == p.last) parts.push_back({math_or_epsilon(e.rules[p.first].read), code_points(p.text).size()});
                else parts.push_back({latex_math(e.rules[p.first].read) + ", \\dots, "
                                      + latex_math(e.rules[p.last].read), 7});
        else
            for (const Rule & r : e.rules)
                parts.push_back({rule_math(m.kind, r), code_points(rule_text(m.kind, r)).size()});
        for (const auto & part : parts)
        {
            const Str & rule = part.first;
            const std::size_t n = part.second + 2;
            if (s.empty()) s = "$" + rule;
            else if (list && length + n <= LINE) s += ", " + rule;
            else
            {
                s += Str(list ? ",$" : "$") + " \\\\ $" + rule;
                lines = true;
                length = 0;
            }
            length += n;
        }
        return s + "$";
    }

    Str edge_options(const ArrowShape & a, bool loop, Str & node)
    {
        if (loop)
        {
            const int angle = (a.loop % 360 + 360) % 360;
            const char * const names[] = {"right", "above right", "above", "above left",
                                          "left", "below left", "below", "below right"};
            const Str name = names[(angle + 22) / 45 % 8];
            if (name.find(' ') == Str::npos) return " [loop " + name + "]";
            node = name;                        // TikZ only knows the other four
            return " [out=" + std::to_string(angle + 15) + ",in=" + std::to_string(angle - 15) + ",loop]";
        }
        const int angle = int(std::lround(std::abs(a.bend) / 5)) * 5;
        if (angle == 0) return "";
        Str s = Str(" [bend ") + (a.bend > 0 ? "left" : "right");
        if (angle != 30) s += "=" + std::to_string(angle);          // 30 is what TikZ does by itself
        // the arrows of the canvas get higher than those of TikZ
        if (angle > 40) s += ",looseness=" + number(0.85 / std::cos(angle * 3.14159265358979 / 180));
        return s + "]";
    }

    double width(const Machine & m)
    {
        double low = 0, high = 0;
        for (const State & s : m.states)
        {
            const bool first = &s == &m.states.front();
            low = first ? s.x : std::min(low, s.x);
            high = first ? s.x : std::max(high, s.x);
        }
        return (high - low) / PIXELS_PER_CM + 3;
    }

    bool has_pills(const Machine & m)
    {
        return std::any_of(m.states.begin(), m.states.end(), [](const State & s)
                           { return state_width(s.name) > 2 * STATE_RADIUS; });
    }

    Str libraries(const Machine & m)
    {
        return Str("\\usetikzlibrary{arrows,automata") + (has_pills(m) ? ",shapes.misc}" : "}");
    }

    Str picture(const Machine & m, const ArrowShapes & shapes)
    {
        // names for the nodes: the state's own if TikZ can handle it
        std::map< int, Str > node;
        std::set< Str > used;
        for (const State & s : m.states)
        {
            const std::vector< Str > c = code_points(s.name);
            Str id;
            for (std::size_t i = 0; i < c.size(); ++i)
                if (letter(c[i]) || digit(c[i])) id += (i == 1 && digit(c[1]) && letter(c[0]) ? "_" : "") + c[i];
                else { id.clear(); break; }
            if (id.empty() || used.count(id)) id = "state " + std::to_string(s.id);
            used.insert(id);
            node[s.id] = id;
        }

        // the start state is at (0, 0)
        const State * origin = m.state(m.start);
        if (!origin && !m.states.empty()) origin = &m.states.front();

        std::vector< Str > options, places;
        std::size_t widest = 0, widest_place = 0;
        for (const State & s : m.states)
        {
            Str o = "state";
            if (s.id == m.start) o += ",initial";
            if (s.accepting) o += ",accepting";
            if (state_width(s.name) > 2 * STATE_RADIUS) o += ",rounded rectangle";
            options.push_back("\\node[" + o + "]");
            places.push_back("(" + node[s.id] + ") at (" + number((s.x - origin->x) / PIXELS_PER_CM) + ","
                             + number((origin->y - s.y) / PIXELS_PER_CM) + ")");
            widest = std::max(widest, options.back().size());
            widest_place = std::max(widest_place, places.back().size());
        }

        Str t = "\\begin{tikzpicture}[>=triangle 60,shorten >=1pt,node distance=2cm,auto,initial text=,\n"
                "                    double distance=2pt]\n";
        for (std::size_t i = 0; i < m.states.size(); ++i)
            t += options[i] + Str(widest + 1 - options[i].size(), ' ') + places[i]
                 + Str(widest_place + 1 - places[i].size(), ' ') + "{$" + latex_math(m.states[i].name) + "$};\n";

        Str lead = "\n\\path[->] ";
        for (const Edge & e : m.edges)
        {
            const auto it = shapes.find({e.from, e.to});
            const ArrowShape a = it == shapes.end() ? ArrowShape() : it->second;
            const bool loop = e.from == e.to;
            Str place;
            const Str edge = edge_options(a, loop, place);
            if (!loop && a.right) place = "swap";
            if (!loop && std::abs(a.label - 0.5) > 0.01) place += (place.empty() ? "pos=" : ",pos=") + number(a.label);
            bool lines = false;
            const Str text = label(m, e, lines);
            if (lines) place += place.empty() ? "align=center" : ",align=center";
            t += lead + "(" + node[e.from] + ") edge" + edge + " node" + (place.empty() ? "" : "[" + place + "]")
                 + " {" + text + "} (" + (loop ? "" : node[e.to]) + ")\n";
            lead = "          ";
        }
        if (!m.edges.empty()) t += ";\n";
        return t + "\\end{tikzpicture}\n";
    }
}

std::string latex_math(const std::string & text)
{
    std::vector< Str > c = code_points(text);
    for (Str & x : c)                           // ₀ to ₉
    {
        const int digit = x.compare(0, 2, "\xe2\x82") == 0 ? static_cast< unsigned char >(x[2]) - 0x80 : 10;
        if (digit < 10) x = std::to_string(digit);
    }
    Str out;
    bool subscript = false;                     // digits after a letter are one
    auto run = [&](std::size_t i, bool (*is)(const Str &))
    {
        Str s;
        while (i < c.size() && is(c[i])) s += c[i++];
        return s;
    };
    for (std::size_t i = 0; i < c.size();)
    {
        if (letter(c[i]))
        {
            const Str word = run(i, letter);
            add(out, word.size() == 1 ? word : "\\mathit{" + word + "}");
            i += word.size();
            subscript = true;
        }
        else if (digit(c[i]) || (subscript && c[i] == "_" && i + 1 < c.size() && digit(c[i + 1])))
        {
            if (c[i] == "_") ++i;
            const Str n = run(i, digit);
            add(out, !subscript ? n : n.size() == 1 ? "_" + n : "_{" + n + "}");
            i += n.size();
            subscript = false;
        }
        else if (c[i] == "'")
        {
            out += out.empty() ? "{}'" : "'";
            ++i;
        }
        else
        {
            const bool comma = c[i] == "," && i + 1 < c.size();
            add(out, comma ? ", " : special(c[i]));
            if (comma && c[i + 1] == " ") ++i;
            ++i;
            subscript = false;
        }
    }
    return out;
}

std::string latex_picture(const Machine & m, const ArrowShapes & shapes)
{
    return "% needs \\usepackage{tikz} and " + libraries(m) + "\n" + picture(m, shapes);
}

std::string latex_document(const Machine & m, const ArrowShapes & shapes)
{
    const bool wide = width(m) > PAGE;
    return "\\documentclass{article}\n"
           "\\usepackage[utf8]{inputenc}\n"
           "\\usepackage[margin=2cm]{geometry}\n"
           "\\usepackage{amssymb}\n"
           "\\usepackage{tikz}\n"
           + libraries(m) + "\n"
           "\\begin{document}\n\n"
           "\\begin{center}\n"
           + Str(wide ? "\\resizebox{\\textwidth}{!}{%\n" : "") + picture(m, shapes) + (wide ? "}\n" : "")
           + "\\end{center}\n\n"
             "\\end{document}\n";
}
}
