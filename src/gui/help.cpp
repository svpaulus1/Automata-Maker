#include "help.h"
#include "theme.h"

#include <QTextBrowser>
#include <QVBoxLayout>

namespace
{
    struct Entry { const char * symbol, * meaning; };
    struct Section
    {
        const char * type, * title;             // type "" is not about one tab
        std::vector< Entry > entries;           // no symbol: a heading
    };

    // HTML
    const std::vector< Section > & sections()
    {
        static const std::vector< Section > s{
            {"", "Everywhere", {
                {"~ &nbsp;&epsilon;", "The <b>empty string</b>: no symbol at all. Type <code>~</code>; the app shows it as "
                                      "&epsilon; (epsilon). Some textbooks write &lambda;."},
                {"eps &nbsp;epsilon", "The same as <code>~</code>, on the arrows of an NFA or PDA. Regular expressions, "
                                      "grammars and inputs only take <code>~</code>, because letters are symbols there."},
                {"a &nbsp;0 &nbsp;(", "A symbol. Every character is a symbol of its own, unless you put spaces between "
                                      "the symbols: <code>id + id</code> has three."},
                {"-&gt; &nbsp;&rarr;", "Arrow. Type <code>-&gt;</code>; the app shows it as &rarr;."},
                {"{q0, q1}", "A set, here of the two states q0 and q1. <code>{}</code> is the empty set."},
                {"Null", "The empty set of states: no branch is left, so nothing can be accepted any more. "
                         "Textbooks write &empty;."},
                {"&bull;", "After the title of a tab: there are changes that are not saved."}}},
            {"dfa", "DFA and NFA", {
                {"", "What you type on the arrows"},
                {"a, b", "Two moves: one that reads a and one that reads b."},
                {"0..9", "A move for every digit; <code>a..z</code> works too, or a part such as <code>a..f</code>. Five "
                         "or more in a row are shown as 0&hellip;9."},
                {"\\s &nbsp;&#x2423;", "The space as a symbol. Type <code>\\s</code>; the app shows it as &#x2423;. In "
                                      "the input of such a machine, a space is a symbol too."},
                {"\\, &nbsp;\\~ &nbsp;\\\\", "The symbols <code>,</code> and <code>~</code> and <code>\\</code> themselves."},
                {"~ &nbsp;eps &nbsp;epsilon", "NFA only: a move that reads nothing. The app shows it as &epsilon;. "
                                              "Leaving the label blank means the same."},
                {"", "Steps"},
                {"Unread", "The part of the input that has not been read yet. <code>&epsilon;</code> means that all of it has."},
                {"waiting", "NFA with <i>One move at a time</i>: the states that still have to read the current symbol. "
                            "They have a dashed outline."},
                {"", "Definition"},
                {"Sigma", "&Sigma;, the input alphabet."},
                {"Q", "The set of states."},
                {"q0", "The start state."},
                {"F", "The set of accepting (final) states."},
                {"delta", "&delta;, the moves: the row is the current state, the column is the symbol that is read, and "
                          "the cell is the next state. In an NFA it is a set, and <code>{}</code> means no move."},
                {"-&gt; &nbsp;*", "In front of a row: the start state, and an accepting state."}}},
            {"regex", "Regular expressions", {
                {"", "What you type"},
                {"ab", "a, then b."},
                {"a|b", "a or b."},
                {"a*", "a any number of times, also not at all."},
                {"a+", "a at least once."},
                {"a?", "a once or not at all."},
                {"( )", "Grouping: <code>(ab)*</code> repeats all of ab."},
                {"~", "The empty string, which the app shows as &epsilon;. <code>()</code> means the same."},
                {"\\*", "The character * itself. This works for every character with a meaning: "
                        "<code>| * + ? ( ) &lt; &gt; \\ ~</code> and the space."},
                {"&lt;if&gt;", "One symbol with the name if. In the input, separate such symbols by spaces."},
                {"{}", "Matches nothing at all, not even the empty string. The app shows it as &empty;. For the two "
                       "characters { and }, type <code>\\{\\}</code>."},
                {"", "What you type with <i>Shorthand</i> ticked"},
                {"\\d &nbsp;\\w &nbsp;\\s", "A digit; a letter, digit or _; a space. The capitals <code>\\D \\W \\S</code> "
                                             "are the opposite: any character but a digit, and so on."},
                {".", "Any character. The characters are the printable ones of ASCII and the space."},
                {"[a-z_]", "One character out of these: a to z or _. <code>[^a-z]</code> is one that is not in the list."},
                {"a{3}", "a exactly 3 times. <code>a{3,}</code> is at least 3 times, <code>a{3,5}</code> 3 to 5 times."},
                {"^ &nbsp;$", "The beginning and the end of the input. You can leave them out: the whole input has to "
                              "match anyway."},
                {"\\.", "The character . itself. This works for every character that is not a letter or digit."},
                {"~ &nbsp;&lt; &nbsp;{}", "Ordinary characters here. For the empty string, use <code>()</code> or <code>?</code>."},
                {"\\b &nbsp;(?=a) &nbsp;(?!a)", "The edge of a word; a must follow; a must not follow. These have no syntax "
                                                "tree, and the steps show the states of the minimal DFA."},
                {"(?i)", "Ignore upper and lower case from here on."},
                {"\\1", "Not possible: the text of an earlier group again. No finite automaton can remember it."},
                {"", "Tree and steps"},
                {"&#x2423;", "The space, as a symbol."},
                {"&middot;", "In the tree: one part after the other."},
                {"What may still follow", "An expression for the rest of the input, given what has been read. If it is "
                                          "&empty;, the input can no longer match."},
                {"Can stop here", "The part that has been read is already a match."}}},
            {"cfg", "Grammars", {
                {"", "What you type"},
                {"S -&gt; aSb", "A rule: the variable S can be replaced by aSb. One rule per line, or separated by "
                                "<code>;</code>. The first variable is the start variable."},
                {"|", "Or: <code>S -&gt; a | b</code> is short for two rules."},
                {"~", "The empty string, which the app shows as &epsilon;: <code>S -&gt; ~</code> removes S."},
                {"", "Variables of a grammar that was made from a PDA"},
                {"[p,X,q]", "Generates what the PDA can read while it goes from state p to state q and removes X from the "
                            "stack."},
                {"[p,X,*]", "Generates what the PDA can read while it goes from state p to an accepting state without "
                            "removing X. It can replace X by other symbols."},
                {"[p,X,Y,q]", "The same for several symbols on the stack, with X on top."},
                {"", "Derivation"},
                {"&rArr;", "One step: one variable is replaced. The underlined variable is the one that is replaced "
                           "next, and the coloured symbols are new."},
                {"", "CYK table"},
                {"{S, A}", "The variables that generate this part of the input. Row k is about parts of length k. "
                           "<code>{}</code> means that no variable does."},
                {"", "Shift-reduce"},
                {"$", "The end of the input."},
                {"s5", "Shift: move the next symbol to the stack and go to state 5 of the parser."},
                {"r2", "Reduce: replace the right hand side of a rule by its variable. The steps below the table show "
                       "which rule that is."},
                {"acc", "Accept."},
                {"5 &nbsp;(under a variable)", "Go to state 5 after reducing to that variable."},
                {"0 E 1 + 6", "The stack, top last: symbols, and the parser states between them."}}},
            {"pda", "PDA", {
                {"", "What you type on the arrows"},
                {"a, X -&gt; YX", "Read a and take X off the top of the stack. Then put two symbols on it, first X and "
                                  "then Y, so that Y, the one on the left, is the new top."},
                {"a, X -&gt; Y Z0", "Two symbols again, Y and Z0. A space only shows where a symbol ends and never goes "
                                    "on the stack. You need it for symbols with more than one character, such as Z0; "
                                    "<code>Y X</code> is the same as <code>YX</code>."},
                {"~, X -&gt; Y", "Read nothing. The app shows every <code>~</code> as &epsilon;. You can also "
                                   "type <code>eps</code> or <code>epsilon</code>."},
                {"a, ~ -&gt; Y", "Take nothing off the stack: Y goes on top of whatever is there."},
                {"a, X -&gt; ~", "Put nothing on the stack: X is only removed."},
                {"0..9, ~ -&gt; X", "A move for every digit: each one puts an X on the stack."},
                {"a..z, a..z -&gt; ~", "26 moves. Ranges in the same move go through their symbols together, so this reads "
                                    "a and removes a, reads b and removes b, and so on. They have to be equally long."},
                {";", "Separates moves, like a new line. <code>/</code> works like <code>-&gt;</code>."},
                {"Z", "The symbol that is on the stack at the start. You can change it under Settings."},
                {"", "Steps"},
                {"XXZ", "The stack, top first."},
                {"push: a, &epsilon; &rarr; a", "With <i>Show all guesses at once</i>: the move, after the state it starts from."},
                {"3 branches", "The ways in which the PDA can have guessed until this step. Click one, or its row in the table, "
                               "to see only its route in the drawing. Click it again to see all of them."},
                {"accepts", "This branch has read all of the input and accepts."},
                {"rejects", "This branch has read all of the input, but does not accept and cannot go on."},
                {"stuck", "No move fits, although there is input left."},
                {"repeats", "Every move leads to a state, position and stack that some branch already had."},
                {"", "Definition"},
                {"Gamma", "&Gamma;, the stack alphabet."},
                {"Z0", "The symbol that is on the stack at the start."},
                {"delta(q, a, X) = {(p, [Y, X])}", "In state q, reading a with X on top: go to state p and replace X by the two "
                                                   "symbols Y and X, with Y on top. "
                                                   "<code>[]</code> puts nothing back."}}},
            {"tm", "Turing machine", {
                {"", "What you type on the arrows"},
                {"0 -&gt; X, R", "On a 0: write X, then move the head to the right."},
                {"L &nbsp;R", "Move the head one cell to the left or to the right."},
                {"N", "Neutral: the head stays where it is. You can also type <code>S</code> (stay)."},
                {"0 -&gt; R", "Short for <code>0 -&gt; 0, R</code>: leave the cell as it is."},
                {"0, 1 -&gt; R", "Two moves with the same action. Moves on one arrow that write the same symbol, or leave "
                              "the cell as it is, are shown like this too."},
                {"0..9 -&gt; X, R", "A move for every digit. Five or more in a row are shown as 0&hellip;9."},
                {"a..z -&gt; A..Z, R", "26 moves: a becomes A, b becomes B, and so on. Both ranges have to be equally long."},
                {";", "Separates moves, like a new line. <code>/</code> works like <code>-&gt;</code>."},
                {"#", "The blank: what is in a cell that has never been written. You can change it under Settings, "
                      "for example if you need # as an input symbol."},
                {"", "Steps"},
                {"01[1]0", "The tape. The brackets are around the cell under the head."},
                {"", "Definition"},
                {"Gamma", "&Gamma;, all symbols that can be on the tape."},
                {"delta(q, 0) = (p, X, R)", "In state q on a 0: go to state p, write X, move right."}}}};
        return s;
    }
}

SymbolHelp::SymbolHelp(QWidget * parent) : QDialog(parent)
{
    setWindowTitle(tr("Symbols"));
    browser_ = new QTextBrowser;
    browser_->setOpenLinks(false);
    QString html = "<p>";
    for (const Section & s : sections())
        if (*s.type) html += QString("<a href='#%1'>%2</a> &nbsp; ").arg(s.type, s.title);
    html += "</p>";
    for (const Section & s : sections())
    {
        html += QString("<h3><a name='%1'></a>%2</h3><table width='100%' cellspacing='0' cellpadding='5'>").arg(s.type, s.title);
        for (const Entry & e : s.entries)
            if (*e.symbol)
                html += QString("<tr><td width='32%'><code>%1</code></td><td>%2</td></tr>").arg(e.symbol, e.meaning);
            else
                html += QString("<tr><td colspan='2' style='color:%1'><b>%2</b></td></tr>")
                            .arg(theme::MUTED.name(), e.meaning);
        html += "</table>";
    }
    browser_->setHtml(html);
    connect(browser_, &QTextBrowser::anchorClicked, this,
            [this](const QUrl & u) { browser_->scrollToAnchor(u.fragment()); });

    auto * box = new QVBoxLayout(this);
    box->setContentsMargins(10, 10, 10, 10);
    box->addWidget(browser_);
    resize(620, 640);
}

void SymbolHelp::showSection(const QString & type)
{
    show();
    raise();
    activateWindow();
    browser_->scrollToAnchor(type == "nfa" ? QString("dfa") : type);
}

QString SymbolHelp::text() const { return browser_->toPlainText(); }
