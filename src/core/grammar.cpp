#include "grammar.h"
#include "bridge.h"

#include "automata.h"

namespace core
{
namespace
{
    typedef std::string Str;
    typedef std::vector< Str > Word;
    typedef ::CFG< Str > Cfg;
    typedef ::Regex< Str > Rx;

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
        if (!t.terminal && t.children.empty())           // A -> ~ gets a leaf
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

    int add_regex(const Rx & r, int parent, Tree & tree)
    {
        const int id = int(tree.size());
        TreeNode node;
        node.parent = parent;
        node.inner = true;
        switch (r.kind())
        {
            case Rx::Kind::EMPTY:   node.label = "∅"; node.inner = false; break;
            case Rx::Kind::EPSILON: node.label = EPSILON; node.inner = false; break;
            case Rx::Kind::SYMBOL:
                node.label = r.sym() == EPSILON ? "\\" + EPSILON : r.sym();
                node.inner = false;
                break;
            case Rx::Kind::STAR:    node.label = "*"; break;
            case Rx::Kind::CONCAT:  node.label = "·"; break;
            case Rx::Kind::UNION:   node.label = "|"; break;
        }
        tree.push_back(node);
        std::vector< int > kids;
        for (const Rx & c : r.children()) kids.push_back(add_regex(c, id, tree));
        tree[id].children = kids;
        return id;
    }
}

Str our_text(Str s)
{
    const Str eps = "ε";
    for (std::size_t i = 0; (i = s.find(eps, i)) != Str::npos; i += EPSILON.size())
        s.replace(i, eps.size(), EPSILON);
    return s;
}

Str library_grammar(const Str & text, bool spaced)
{
    Str out, line;
    if (spaced)
    {
        // EPSILON on its own; "a~b" is a name like any other
        const Str t = " " + text + " ", space = " \t\r\n;|";
        for (std::size_t i = 1; i + 1 < t.size(); ++i)
        {
            const bool alone = (space.find(t[i - 1]) != Str::npos || t.compare(i - 1, 1, ">") == 0)
                               && space.find(t[i + 1]) != Str::npos;
            if (t.compare(i, 1, EPSILON) == 0 && alone) out += "ε";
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
            out += (c == EPSILON ? "ε" : c) + " ";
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
                                          our_text(line.substr(j + 3))});
        }
    }
    catch (const std::exception & e) { run.slr_error = e.what(); }
    return run;
}

Str library_regex(const Str & text)
{
    Str out;
    bool escaped = false, bracket = false;
    for (const Str & c : code_points(text))
    {
        const bool plain = !bracket && !escaped;
        if (plain && c == EPSILON) out += "ε";
        else if (plain && c.size() > 1 && c != "ε" && c != "∅") out += "<" + c + ">";
        else out += c;
        if (!escaped && c == "<") bracket = true;
        if (!escaped && c == ">") bracket = false;
        escaped = !escaped && c == "\\";
    }
    try { Rx::parse(out); }
    catch (const std::exception & e) { throw std::invalid_argument(our_text(e.what())); }
    return out;
}

Str regex_text(const Str & library_text)
{
    Str out;
    bool escaped = false, bracket = false;
    for (const Str & c : code_points(library_text))
    {
        const bool plain = !bracket && !escaped;
        if (plain && c == "ε") out += EPSILON;
        else if (plain && c == EPSILON) out += "\\" + c;     // a symbol that looks like it
        else out += c;
        if (!escaped && c == "<") bracket = true;
        if (!escaped && c == ">") bracket = false;
        escaped = !escaped && c == "\\";
    }
    return out;
}

RegexRun run_regex(const Str & text, const Str & input)
{
    Rx r = Rx::parse(library_regex(text));
    RegexRun run;
    run.input = parse_word(input, automata_detail::sorted< Str >(r.symbols()));
    run.accepted = r(run.input);

    auto show = [](const Rx & x)
    {
        if (x.size() > 2000) return Str("(too long to show)");
        return regex_text(x.str());
    };
    run.steps.push_back({0, show(r), r.nullable()});
    for (std::size_t i = 0; i < run.input.size(); ++i)
    {
        r = r.derivative(run.input[i]);
        run.steps.push_back({int(i + 1), show(r), r.nullable()});
        if (r.kind() == Rx::Kind::EMPTY) break;
    }

    const RegexStep & last = run.steps.back();
    if (run.accepted)
        run.summary = "What remains contains the empty string, so the word may end here.";
    else if (last.rest == "∅")
        run.summary = "Nothing can start with "
                      + word_text(Word(run.input.begin(), run.input.begin() + last.consumed)) + ".";
    else
        run.summary = "The word ended, but " + last.rest + " still has to follow.";
    return run;
}

Tree regex_tree(const Str & text)
{
    const Rx r = Rx::parse(library_regex(text));
    Tree tree;
    if (r.size() <= 400) add_regex(r, -1, tree);
    return tree;
}
}
