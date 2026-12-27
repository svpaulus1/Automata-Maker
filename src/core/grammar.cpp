#include "grammar.h"
#include "bridge.h"
#include "shorthand.h"

#include <algorithm>

namespace core
{
namespace
{
    typedef std::string Str;
    typedef std::vector< Str > Word;
    typedef ::CFG< Str > Cfg;

    // Number the nodes of a parse tree; every node still has step 0.
    int flatten(const ::ParseTree< Str > & t, int parent, Tree & tree)
    {
        const int id = int(tree.size());
        TreeNode node;
        node.label = t.symbol;
        node.inner = !t.terminal;
        node.parent = parent;
        tree.push_back(node);
        std::vector< int > kids;
        for (const auto & c : t.children) kids.push_back(flatten(c, id, tree));
        if (!t.terminal && t.children.empty())           // A -> ε gets a leaf
        {
            kids.push_back(int(tree.size()));
            TreeNode eps;
            eps.label = EPSILON;
            eps.parent = id;
            tree.push_back(eps);
        }
        tree[id].children = kids;
        return id;
    }

    // Expand the leftmost (or rightmost) variable until none is left.
    Derivation derive(Tree tree, bool leftmost)
    {
        Derivation d;
        DerivationStep s;
        s.form = {0};
        d.steps.push_back(s);
        for (;;)
        {
            const std::vector< int > & form = d.steps.back().form;
            int at = -1;
            for (std::size_t i = 0; i < form.size(); ++i)
                if (tree[form[i]].inner && (at < 0 || !leftmost)) at = int(i);
            if (at < 0) break;

            const int node = form[at];
            const std::vector< int > & kids = tree[node].children;
            DerivationStep next;
            next.expanded = node;
            next.rule = tree[node].label + " →";
            next.form.assign(form.begin(), form.begin() + at);
            for (int k : kids)
            {
                next.rule += " " + tree[k].label;
                tree[k].step = int(d.steps.size());
                if (tree[k].label != EPSILON) next.form.push_back(k);
            }
            next.form.insert(next.form.end(), form.begin() + at + 1, form.end());
            d.steps.push_back(next);
        }
        d.tree = tree;
        return d;
    }

    // group: three or more symbols to choose from share a leaf, such as [a-z].
    int add_regex(const Rx & r, bool group, int parent, Tree & tree)
    {
        const int id = int(tree.size());
        TreeNode node;
        node.parent = parent;
        node.inner = r.kind() == Rx::Kind::STAR || r.kind() == Rx::Kind::CONCAT || r.kind() == Rx::Kind::UNION;
        std::vector< Rx > parts = r.children();
        Word symbols;
        switch (r.kind())
        {
            case Rx::Kind::EMPTY:   node.label = EMPTY_SET; break;
            case Rx::Kind::EPSILON: node.label = EPSILON; break;
            case Rx::Kind::SYMBOL:
                node.label = r.sym() == TYPED_EPSILON && !group ? "\\" + r.sym() : r.sym();
                break;
            case Rx::Kind::STAR:    node.label = "*"; break;
            case Rx::Kind::CONCAT:  node.label = "·"; break;
            case Rx::Kind::UNION:
                node.label = "|";
                for (const Rx & c : parts) if (c.kind() == Rx::Kind::SYMBOL) symbols.push_back(c.sym());
                break;
        }
        if (group && symbols.size() > 2)
        {
            TreeNode leaf;
            leaf.label = class_text(symbols);
            leaf.parent = parent;
            if (symbols.size() == parts.size())
            {
                tree.push_back(leaf);
                return id;
            }
            tree.push_back(node);
            leaf.parent = id;
            tree[id].children.push_back(id + 1);
            tree.push_back(leaf);
            parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Rx & c)
                                       { return c.kind() == Rx::Kind::SYMBOL; }), parts.end());
        }
        else tree.push_back(node);
        std::vector< int > kids = tree[id].children;
        for (const Rx & c : parts) kids.push_back(add_regex(c, group, id, tree));
        tree[id].children = kids;
        return id;
    }

    // The steps of a regex that only an automaton can follow: the states of
    // its minimal DFA take the place of the expressions.
    RegexRun follow_dfa(const Str & text, const Word & input)
    {
        const Machine m = regex_to_dfa(text, true).machine;
        RegexRun run;
        run.input = input;
        int q = m.start;
        for (std::size_t i = 0;; ++i)
        {
            const bool accepting = m.state(q)->accepting;
            const Edge * loop = m.edge(q, q);
            const bool dead = !accepting && std::count_if(m.edges.begin(), m.edges.end(), [q](const Edge & e)
                                                          { return e.from == q; }) == (loop ? 1 : 0);
            run.steps.push_back({int(i), dead ? EMPTY_SET : "what the minimal DFA accepts from " + m.state(q)->name,
                                 accepting});
            run.accepted = accepting && i == input.size();
            if (dead || i == input.size()) return run;
            int next = -1;
            for (const Edge & e : m.edges)
                for (const Rule & r : e.rules) if (e.from == q && r.read == input[i]) next = e.to;
            if (next < 0)                       // not in the alphabet
            {
                run.steps.push_back({int(i + 1), EMPTY_SET, false});
                return run;
            }
            q = next;
        }
    }
}

Str library_grammar(const Str & text, bool spaced)
{
    Str out, line;
    if (spaced)
    {
        // ~ on its own; "a~b" is a name like any other
        const Str t = " " + text + " ", space = " \t\r\n;|";
        for (std::size_t i = 1; i + 1 < t.size(); ++i)
        {
            const bool alone = (space.find(t[i - 1]) != Str::npos || t.compare(i - 1, 1, ">") == 0)
                               && space.find(t[i + 1]) != Str::npos;
            if (t.compare(i, 1, TYPED_EPSILON) == 0 && alone) out += EPSILON;
            else out += t[i];
        }
        return out;
    }
    auto flush = [&]
    {
        // keep the arrow, put a space around every other character
        for (std::size_t i = 0; i < line.size();)
        {
            if (line.compare(i, 2, "->") == 0) { out += " -> "; i += 2; continue; }
            const Str c = code_points(line.substr(i, 4))[0];
            out += (c == TYPED_EPSILON ? EPSILON : c) + " ";
            i += c.size();
        }
        out += "\n";
        line.clear();
    };
    for (char c : text)
        if (c == '\n' || c == ';') flush();
        else line += c;
    flush();
    return out;
}

GrammarRun run_grammar(const Str & text, bool spaced, const Str & input)
{
    const Cfg G = Cfg::from_string(library_grammar(text, spaced));
    GrammarRun run;
    run.start = G.S();
    run.input = parse_word(input, automata_detail::sorted< Str >(G.Sigma()));
    const Word & w = run.input;
    if (w.size() > MAX_WORD)
        throw std::invalid_argument("The input is limited to " + std::to_string(MAX_WORD) + " symbols here.");

    bool known = true;
    for (const Str & a : w)
        if (known && !is_member(a, G.Sigma()))
        {
            known = false;
            run.summary = a + " is not a terminal of this grammar.";
        }

    if (auto t = known ? G.parse_tree(w) : std::nullopt)
    {
        run.accepted = true;
        Tree tree;
        flatten(*t, -1, tree);
        run.leftmost = derive(tree, true);
        run.rightmost = derive(tree, false);
        run.summary = "Generated in " + std::to_string(run.leftmost.steps.size() - 1) + " steps.";
    }
    else if (known)
        run.summary = G.S() + " does not derive " + word_text(w) + ".";

    if (known)
        for (const auto & row : G.CYK_table(w))
        {
            run.cyk.emplace_back();
            for (const auto & cell : row)
                run.cyk.back().push_back(cell.empty() ? "{}" : std::to_string(cell));
        }

    try
    {
        const ::SLRParser< Str > P(G);
        run.slr_table = P.table_str();
        for (const Str & line : P.trace(w))
        {
            // "stack | input | action"; no symbol can be "|"
            const std::size_t i = line.find(" | "), j = line.rfind(" | ");
            if (i == Str::npos) run.slr_steps.push_back({"", "", line});
            else run.slr_steps.push_back({line.substr(0, i), line.substr(i + 3, j - i - 3),
                                          line.substr(j + 3)});
        }
    }
    catch (const std::exception & e) { run.slr_error = e.what(); }
    return run;
}

Str library_regex(const Str & text)
{
    Str out;
    bool escaped = false, bracket = false;
    const std::vector< Str > all = code_points(text);
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const Str & c = all[i];
        const bool plain = !bracket && !escaped;
        if (!bracket && escaped && c == " ")
        {
            out.back() = '<';                   // the symbol ␣ instead of an escaped space
            out += SPACE + ">";
            escaped = false;
            continue;
        }
        std::size_t next = i + 1;               // spaces have no meaning
        while (next < all.size() && all[next] == " ") ++next;
        if (plain && c == "{" && next < all.size() && all[next] == "}")
        {
            out += EMPTY_SET;
            i = next;
            continue;
        }
        if (plain && c == TYPED_EPSILON) out += EPSILON;
        else if (plain && c.size() > 1 && c != EPSILON && c != EMPTY_SET) out += "<" + c + ">";
        else out += c;
        if (!escaped && c == "<") bracket = true;
        if (!escaped && c == ">") bracket = false;
        escaped = !escaped && c == "\\";
    }
    try { Rx::parse(out); }
    catch (const std::exception & e) { throw std::invalid_argument(e.what()); }
    return out;
}

Str regex_text(const Str & library_text, bool editable)
{
    Str out;
    bool escaped = false, bracket = false;
    const std::vector< Str > all = code_points(library_text);
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const Str & c = all[i];
        const bool plain = !bracket && !escaped;
        if (plain && c == EPSILON) out += editable ? TYPED_EPSILON : EPSILON;
        else if (plain && c == EMPTY_SET) out += editable ? TYPED_EMPTY_SET : EMPTY_SET;
        else if (plain && c == TYPED_EPSILON) out += "\\" + c;   // the symbol ~
        else if (plain && c == "{" && i + 1 < all.size() && all[i + 1] == "}")
        {
            out += "\\{\\}";                    // the symbols { and }
            ++i;
        }
        else out += c;
        if (!escaped && c == "<") bracket = true;
        if (!escaped && c == ">") bracket = false;
        escaped = !escaped && c == "\\";
    }
    return out;
}

RegexRun run_regex(const Str & text, const Str & input, bool shorthand)
{
    RegexRun run;
    if (shorthand) run.input = shorthand_word(input);
    const std::optional< Rx > regex = shorthand ? shorthand_regex(text) : Rx::parse(library_regex(text));
    if (!regex) run = follow_dfa(text, run.input);
    else
    {
        Rx r = *regex;
        if (!shorthand) run.input = parse_word(input, automata_detail::sorted< Str >(r.symbols()));
        run.accepted = r(run.input);

        auto show = [shorthand](const Rx & x)
        {
            if (!shorthand && x.size() > 2000) return Str("(too long to show)");
            const Str s = shorthand ? shorthand_text(x) : regex_text(x.str());
            return s.size() > 5000 ? Str("(too long to show)") : s;
        };
        run.steps.push_back({0, show(r), r.nullable()});
        for (std::size_t i = 0; i < run.input.size(); ++i)
        {
            r = r.derivative(run.input[i]);
            run.steps.push_back({int(i + 1), show(r), r.nullable()});
            if (r.kind() == Rx::Kind::EMPTY) break;
        }
    }

    const RegexStep & last = run.steps.back();
    if (run.accepted)
        run.summary = "What remains contains the empty string, so the word may end here.";
    else if (last.rest == EMPTY_SET)
        run.summary = "Nothing can start with "
                      + word_text(Word(run.input.begin(), run.input.begin() + last.consumed)) + ".";
    else
        run.summary = "The word ended, but " + last.rest + " still has to follow.";
    return run;
}

Tree regex_tree(const Str & text, bool shorthand, Str * note)
{
    const std::optional< Rx > r = shorthand ? shorthand_regex(text) : Rx::parse(library_regex(text));
    Tree tree;
    if (r) add_regex(*r, shorthand, -1, tree);
    Str s;
    if (!r)
        s = "Lookaheads and anchors such as \\b have no syntax tree. The steps follow the minimal DFA instead.";
    else if (tree.size() > 400)
    {
        tree.clear();
        s = "The syntax tree has too many nodes to draw.";
    }
    else if (shorthand && tree[0].label == EMPTY_SET)
        s = "No input matches this. An input can have printable ASCII characters and spaces, but no "
            "tabs or line breaks.";
    if (note) *note = s;
    return tree;
}
}
