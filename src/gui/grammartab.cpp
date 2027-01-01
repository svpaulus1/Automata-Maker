#include "grammartab.h"
#include "examples.h"
#include "steptable.h"
#include "theme.h"
#include "treeview.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
    QString qs(const std::string & s) { return QString::fromStdString(s); }
}

GrammarTab::GrammarTab(QWidget * parent) : DocumentTab(parent)
{
    // left: the grammar
    text_ = new QPlainTextEdit;
    text_->setObjectName("grammar");
    text_->setFont(theme::mono(12));
    text_->setPlaceholderText(tr("S -> aSb | ~"));
    spaced_ = new QCheckBox(tr("Symbols are separated by spaces"));
    spaced_->setToolTip(tr("On:  E -> E + id  has the terminals + and id.\n"
                           "Off: every character is a symbol, as in  S -> aSb"));
    auto * help = new QLabel(tr("One rule per line. | separates alternatives, ~ is ε, the empty string. "
                                "The first rule's variable is the start variable; anything that is "
                                "never on the left of -> is a terminal. Press F1 for more."));
    help->setObjectName("hint");
    help->setWordWrap(true);
    auto * to_pda = new QPushButton(tr("To PDA"));
    to_pda->setToolTip(tr("A one-state PDA that accepts the same language by empty stack"));
    auto * title = new QLabel(tr("Grammar"));
    title->setObjectName("heading");

    auto * left = new QWidget;
    auto * form = new QVBoxLayout(left);
    form->setContentsMargins(12, 10, 4, 4);
    form->setSpacing(8);
    form->addWidget(title);
    form->addWidget(text_, 1);
    form->addWidget(spaced_);
    form->addWidget(help);
    form->addWidget(to_pda, 0, Qt::AlignLeft);

    // middle: the parse tree
    tree_ = new TreeView(tr("Run an input to see its parse tree grow."));
    auto * middle = new QWidget;
    auto * middle_box = new QVBoxLayout(middle);
    middle_box->setContentsMargins(4, 10, 4, 4);
    middle_box->addWidget(tree_);

    // right: derivation, CYK, SLR
    order_ = new QComboBox;
    order_->addItems({tr("Leftmost derivation"), tr("Rightmost derivation")});
    lines_ = new QTextBrowser;
    lines_->setOpenLinks(false);
    lines_->setFont(theme::mono(11));
    auto * derivation_page = new QWidget;
    auto * derivation_box = new QVBoxLayout(derivation_page);
    derivation_box->setContentsMargins(0, 8, 0, 0);
    derivation_box->addWidget(order_, 0, Qt::AlignLeft);
    derivation_box->addWidget(lines_, 1);

    cyk_ = new QTableWidget;
    cyk_->setObjectName("cyk");
    cyk_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    cyk_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    auto * cyk_help = new QLabel(tr("A cell lists the variables that generate one part of the input: the column is "
                                    "where the part starts, the row is how many symbols it has. Point at a cell "
                                    "to see its part."));
    cyk_help->setObjectName("hint");
    cyk_help->setWordWrap(true);
    auto * cyk_page = new QWidget;
    auto * cyk_box = new QVBoxLayout(cyk_page);
    cyk_box->setContentsMargins(0, 8, 0, 0);
    cyk_box->addWidget(cyk_help);
    cyk_box->addWidget(cyk_, 1);

    slr_table_ = new QPlainTextEdit;
    slr_table_->setReadOnly(true);
    slr_table_->setFont(theme::mono());
    slr_table_->setLineWrapMode(QPlainTextEdit::NoWrap);
    slr_steps_ = new StepTable({tr("Stack"), tr("Unread"), tr("Action")});
    auto * slr = new QSplitter(Qt::Vertical);
    slr->addWidget(slr_table_);
    slr->addWidget(slr_steps_);

    info_ = new QTabWidget;
    info_->addTab(derivation_page, tr("Derivation"));
    info_->addTab(cyk_page, tr("CYK table"));
    info_->addTab(slr, tr("Shift-reduce"));
    info_->addTab(description_ = newDescriptionBox(), tr("Description"));
    report_ = new QPlainTextEdit;
    report_->setObjectName("report");
    report_->setReadOnly(true);
    report_->setFont(theme::mono());
    info_->addTab(report_, tr("Conversion"));
    info_->setTabVisible(info_->indexOf(report_), false);
    auto * right = new QWidget;
    auto * right_box = new QVBoxLayout(right);
    right_box->setContentsMargins(4, 2, 12, 4);
    right_box->addWidget(info_);

    split_ = new QSplitter;
    split_->addWidget(left);
    split_->addWidget(middle);
    split_->addWidget(right);
    split_->setSizes({280, 480, 480});
    split_->setChildrenCollapsible(false);

    run_ = new RunBar;
    auto * box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    box->addWidget(split_, 1);
    box->addWidget(run_);

    connect(text_, &QPlainTextEdit::textChanged, this, [this]
    {
        // undo and redo of setGrammar() also change how the symbols are separated
        const QString t = text_->toPlainText();
        if (before_ && (t == *before_ || t == after_)) spaced_->setChecked(t == after_);
        run_->reset();
    });
    for (QPlainTextEdit * t : {text_, description_})
        connect(t->document(), &QTextDocument::modificationChanged, this, &DocumentTab::modifiedChanged);
    connect(spaced_, &QCheckBox::clicked, this, [this]
    {
        run_->reset();
        text_->document()->setModified(true);
    });
    connect(order_, &QComboBox::activated, this, [this] { if (result_.accepted) loadDerivation(); });
    connect(lines_, &QTextBrowser::anchorClicked, this,
            [this](const QUrl & u) { run_->goTo(u.toString().mid(1).toInt()); });
    connect(run_, &RunBar::runRequested, this, &GrammarTab::compute);
    connect(run_, &RunBar::stepChanged, this, &GrammarTab::showStep);
    connect(to_pda, &QPushButton::clicked, this, [this]
    {
        try
        {
            core::Conversion c = core::grammar_to_pda(text_->toPlainText().toStdString(), spaced_->isChecked());
            c.machine.description = description_->toPlainText().toStdString();
            emit machineProduced(c.machine, run_->input(), qs(c.report));
        }
        catch (const std::exception & e) { run_->showError(QString::fromUtf8(e.what())); }
    });
    loadExample(0);
}

const core::Derivation & GrammarTab::derivation() const
{
    return order_->currentIndex() == 0 ? result_.leftmost : result_.rightmost;
}

QString GrammarTab::derivationText() const { return lines_->toPlainText(); }

void GrammarTab::compute()
{
    try
    {
        result_ = core::run_grammar(text_->toPlainText().toStdString(), spaced_->isChecked(),
                                    run_->input().toStdString());
    }
    catch (const std::exception & e)
    {
        run_->showError(QString::fromUtf8(e.what()));
        return;
    }

    const int n = int(result_.cyk.size());
    cyk_->setRowCount(n);
    cyk_->setColumnCount(n);
    QStringList columns, rows;
    for (int i = 0; i < n; ++i)
    {
        columns << qs(result_.input[i]);
        rows << QString::number(i + 1);
        for (int c = 0; c < n; ++c)
        {
            auto * item = new QTableWidgetItem(c < n - i ? qs(result_.cyk[i][c]) : QString());
            if (c >= n - i) item->setBackground(theme::PANEL);
            if (item->text() == "{}") item->setForeground(theme::FAINT);
            if (c < n - i) item->setToolTip(cykHint(i + 1, c));
            if (i == n - 1 && c == 0) item->setBackground(result_.accepted ? theme::GOOD_SOFT : theme::BAD_SOFT);
            cyk_->setItem(i, c, item);
        }
    }
    cyk_->setHorizontalHeaderLabels(columns);
    cyk_->setVerticalHeaderLabels(rows);
    if (n <= 40) cyk_->resizeColumnsToContents();

    slr_table_->setPlainText(result_.slr_error.empty() ? qs(result_.slr_table) : qs(result_.slr_error));
    QList< QStringList > steps;
    for (const core::ShiftReduceStep & s : result_.slr_steps) steps << QStringList{qs(s.stack), qs(s.input), qs(s.action)};
    slr_steps_->setRows(steps);
    if (info_->currentWidget() == description_ || info_->currentWidget() == report_) info_->setCurrentIndex(0);
    loadDerivation();
}

// What a cell of the CYK table says, in words.
QString GrammarTab::cykHint(int length, int from) const
{
    const auto first = result_.input.begin() + from;
    const QString part = qs(core::word_text(std::vector< std::string >(first, first + length)));
    const QString variables = qs(result_.cyk[length - 1][from]);
    const bool none = variables == "{}", all = length == int(result_.input.size());
    const QString where = all ? tr("the whole input")
                          : length == 1 ? tr("symbol %1").arg(from + 1)
                                        : tr("symbols %1 to %2").arg(from + 1).arg(from + length);
    QString text = tr("Part: %1  (%2)").arg(part, where) + "\n"
                   + (none ? tr("No variable generates it.")
                           : tr("Generated by: %1").arg(variables.mid(1, variables.size() - 2)));
    if (all)
        text += "\n" + (result_.accepted ? tr("The start variable %1 is one of them, so the input is accepted.")
                         : none ? tr("The start variable %1 does not either, so the input is rejected.")
                                : tr("The start variable %1 is not one of them, so the input is rejected."))
                           .arg(qs(result_.start));
    return text;
}

void GrammarTab::loadDerivation()
{
    tree_->setTree(derivation().tree);
    run_->load(int(derivation().steps.size()),
               result_.accepted ? core::Verdict::ACCEPTED : core::Verdict::REJECTED, qs(result_.summary));
}

// One sentential form.  Highlighted: what the last rule produced.  Underlined:
// the variable that is replaced next.
QString GrammarTab::formHtml(const core::Derivation & d, int step) const
{
    const core::DerivationStep & s = d.steps[step];
    const int next = step + 1 < int(d.steps.size()) ? d.steps[step + 1].expanded : -1;
    const bool wide = std::any_of(d.tree.begin(), d.tree.end(), [](const core::TreeNode & n)
                                  { return core::code_points(n.label).size() > 1; });
    QString html;
    for (int n : s.form)
    {
        QString t = qs(d.tree[n].label).toHtmlEscaped();
        if (n == next) t = "<u><b>" + t + "</b></u>";
        if (step > 0 && d.tree[n].step == step)
            t = QString("<span style='background:%1'>%2</span>").arg(theme::ACTIVE.name(), t);
        html += (wide && !html.isEmpty() ? " " : "") + t;
    }
    return html.isEmpty() ? qs(core::EPSILON) : html;
}

void GrammarTab::showStep(int index, int)
{
    if (index < 0)
    {
        result_ = core::GrammarRun();
        lines_->clear();
        tree_->setTree({});
        cyk_->setRowCount(0);
        cyk_->setColumnCount(0);
        slr_table_->clear();
        slr_steps_->clear();
        return;
    }
    const core::Derivation & d = derivation();
    QString html = "<table cellspacing='0' cellpadding='3'>";
    for (int i = 0; i <= index; ++i)
    {
        const QString back = i == index ? theme::PRIMARY_SOFT.name() : theme::PAPER.name();
        html += QString("<tr style='background:%1'><td><a href='#%2' style='color:%3;text-decoration:none'>%2</a>"
                        "</td><td>%4</td><td>%5</td><td style='color:%3'>&nbsp;&nbsp;%6</td></tr>")
                    .arg(back).arg(i).arg(theme::MUTED.name(), i ? "⇒" : "", formHtml(d, i),
                                          qs(d.steps[i].rule).toHtmlEscaped());
    }
    lines_->setHtml(html + "</table>");
    lines_->verticalScrollBar()->setValue(lines_->verticalScrollBar()->maximum());
    tree_->setStep(index, index + 1 < int(d.steps.size()) ? d.steps[index + 1].expanded : -1);
}

void GrammarTab::setGrammar(const QString & text, const QString & input, const QString & description,
                            const QString & report)
{
    before_.reset();
    if (!spaced_->isChecked()) before_ = text_->toPlainText();
    after_ = text;
    // selecting and inserting (rather than setPlainText) keeps the undo history
    text_->selectAll();
    text_->insertPlainText(text);
    spaced_->setChecked(true);
    text_->moveCursor(QTextCursor::Start);
    description_->selectAll();
    description_->insertPlainText(description);
    run_->reset();
    run_->setInput(input);
    report_->setPlainText(report);
    info_->setTabVisible(info_->indexOf(report_), true);
    info_->setCurrentWidget(report_);
    makeRoomForTabs(info_);

    // make room for the longest rule, as long as the tree can still be read
    double longest = 0;
    for (const QString & line : text.split('\n'))
        longest = std::max(longest, QFontMetricsF(text_->font()).horizontalAdvance(line));
    QList< int > sizes = split_->sizes();
    const int more = std::min(int(longest) + 60 - sizes[0], sizes[1] - 300);
    if (more <= 0) return;
    sizes[0] += more;
    sizes[1] -= more;
    split_->setSizes(sizes);
}

void GrammarTab::start(const QString & text, bool spaced, const QString & input, const QString & description)
{
    before_.reset();
    info_->setTabVisible(info_->indexOf(report_), false);
    text_->setPlainText(text);
    spaced_->setChecked(spaced);
    run_->setInput(input);
    description_->setPlainText(description);
    info_->setCurrentIndex(description.isEmpty() ? 0 : info_->indexOf(description_));
    setSaved();
}

void GrammarTab::undo() { (description_->hasFocus() ? description_ : text_)->undo(); }
void GrammarTab::redo() { (description_->hasFocus() ? description_ : text_)->redo(); }

bool GrammarTab::isModified() const
{
    return text_->document()->isModified() || description_->document()->isModified();
}

void GrammarTab::setSaved()
{
    text_->document()->setModified(false);
    description_->document()->setModified(false);
}

void GrammarTab::newDocument() { start(QString(), false, QString(), QString()); }

QJsonObject GrammarTab::save() const
{
    return {{"grammar", text_->toPlainText()}, {"spaced", spaced_->isChecked()}, {"input", run_->input()},
            {"description", description_->toPlainText()}};
}

void GrammarTab::load(const QJsonObject & o)
{
    if (!o["grammar"].isString()) throw std::runtime_error("The file has no grammar.");
    start(o["grammar"].toString(), o["spaced"].toBool(), o["input"].toString(), o["description"].toString());
}

QStringList GrammarTab::exampleTitles() const
{
    QStringList l;
    for (const auto & ex : core::grammar_examples()) l << qs(ex.title);
    return l;
}

void GrammarTab::loadExample(int i)
{
    const auto ex = core::grammar_examples().at(i);
    start(qs(ex.text), ex.spaced, qs(ex.input), qs(ex.description));
}
