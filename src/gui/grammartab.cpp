#include "grammartab.h"
#include "examples.h"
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

    QTableWidget * plain_table()
    {
        auto * t = new QTableWidget;
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        return t;
    }
}

GrammarTab::GrammarTab(QWidget * parent) : DocumentTab(parent)
{
    // left: the grammar
    text_ = new QPlainTextEdit;
    text_->setObjectName("grammar");
    text_->setFont(theme::mono(12));
    text_->setPlaceholderText(tr("S -> aSb | ε"));
    spaced_ = new QCheckBox(tr("Symbols are separated by spaces"));
    spaced_->setToolTip(tr("On:  E -> E + id  has the terminals + and id.\n"
                           "Off: every character is a symbol, as in  S -> aSb"));
    auto * help = new QLabel(tr("One rule per line. | separates alternatives, ε is the empty string. "
                                "The first rule's variable is the start variable; anything that is "
                                "never on the left of -> is a terminal."));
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

    cyk_ = plain_table();
    cyk_->setToolTip(tr("Row k, column i: the variables that derive the k symbols starting at position i.\n"
                        "The word is generated if the start variable is in the last row."));

    slr_table_ = new QPlainTextEdit;
    slr_table_->setReadOnly(true);
    slr_table_->setFont(theme::mono());
    slr_table_->setLineWrapMode(QPlainTextEdit::NoWrap);
    slr_steps_ = plain_table();
    slr_steps_->setColumnCount(3);
    slr_steps_->setHorizontalHeaderLabels({tr("Stack"), tr("Unread"), tr("Action")});
    slr_steps_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    slr_steps_->horizontalHeader()->setStretchLastSection(true);
    auto * slr = new QSplitter(Qt::Vertical);
    slr->addWidget(slr_table_);
    slr->addWidget(slr_steps_);

    info_ = new QTabWidget;
    info_->addTab(derivation_page, tr("Derivation"));
    info_->addTab(cyk_, tr("CYK table"));
    info_->addTab(slr, tr("Shift-reduce"));
    auto * right = new QWidget;
    auto * right_box = new QVBoxLayout(right);
    right_box->setContentsMargins(4, 2, 12, 4);
    right_box->addWidget(info_);

    auto * split = new QSplitter;
    split->addWidget(left);
    split->addWidget(middle);
    split->addWidget(right);
    split->setSizes({280, 480, 480});
    split->setChildrenCollapsible(false);

    run_ = new RunBar;
    auto * box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    box->addWidget(split, 1);
    box->addWidget(run_);

    connect(text_, &QPlainTextEdit::textChanged, run_, &RunBar::reset);
    connect(text_->document(), &QTextDocument::modificationChanged, this, &DocumentTab::modifiedChanged);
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
            const core::Conversion c = core::grammar_to_pda(text_->toPlainText().toStdString(), spaced_->isChecked());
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
            if (item->text() == "∅") item->setForeground(theme::FAINT);
            if (i == n - 1 && c == 0) item->setBackground(result_.accepted ? theme::GOOD_SOFT : theme::BAD_SOFT);
            cyk_->setItem(i, c, item);
        }
    }
    cyk_->setHorizontalHeaderLabels(columns);
    cyk_->setVerticalHeaderLabels(rows);
    if (n <= 40) cyk_->resizeColumnsToContents();

    slr_table_->setPlainText(result_.slr_error.empty() ? qs(result_.slr_table) : qs(result_.slr_error));
    slr_steps_->setRowCount(int(result_.slr_steps.size()));
    for (int i = 0; i < slr_steps_->rowCount(); ++i)
    {
        const core::ShiftReduceStep & s = result_.slr_steps[i];
        slr_steps_->setItem(i, 0, new QTableWidgetItem(qs(s.stack)));
        slr_steps_->setItem(i, 1, new QTableWidgetItem(qs(s.input)));
        slr_steps_->setItem(i, 2, new QTableWidgetItem(qs(s.action)));
    }
    loadDerivation();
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
    return html.isEmpty() ? "ε" : html;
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
        slr_steps_->setRowCount(0);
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

void GrammarTab::start(const QString & text, bool spaced, const QString & input)
{
    text_->setPlainText(text);
    spaced_->setChecked(spaced);
    run_->setInput(input);
    text_->document()->setModified(false);
}

void GrammarTab::undo() { text_->undo(); }
void GrammarTab::redo() { text_->redo(); }
bool GrammarTab::isModified() const { return text_->document()->isModified(); }
void GrammarTab::setSaved() { text_->document()->setModified(false); }
void GrammarTab::newDocument() { start(QString(), false, QString()); }

QJsonObject GrammarTab::save() const
{
    return {{"grammar", text_->toPlainText()}, {"spaced", spaced_->isChecked()}, {"input", run_->input()}};
}

void GrammarTab::load(const QJsonObject & o)
{
    if (!o["grammar"].isString()) throw std::runtime_error("The file has no grammar.");
    start(o["grammar"].toString(), o["spaced"].toBool(), o["input"].toString());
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
    start(qs(ex.text), ex.spaced, qs(ex.input));
}
