#include "regextab.h"
#include "examples.h"
#include "tape.h"
#include "theme.h"
#include "treeview.h"

#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

namespace
{
    QString qs(const std::string & s) { return QString::fromStdString(s); }

    QStringList qlist(const std::vector< std::string > & v)
    {
        QStringList l;
        for (const std::string & s : v) l << qs(s);
        return l;
    }
}

RegexTab::RegexTab(QWidget * parent) : DocumentTab(parent)
{
    text_ = new QLineEdit;
    text_->setObjectName("regex");
    text_->setPlaceholderText(tr("Regular expression, e.g. (a|b)*abb"));
    text_->setFont(theme::mono(14));
    error_ = new QLabel;
    error_->setTextFormat(Qt::PlainText);
    error_->setWordWrap(true);
    tree_ = new TreeView(tr("The syntax tree of the expression appears here."));
    steps_ = new QTableWidget(0, 4);
    steps_->setHorizontalHeaderLabels({tr("Step"), tr("Read"), tr("What may still follow"), tr("Can stop here")});
    steps_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    steps_->setSelectionBehavior(QAbstractItemView::SelectRows);
    steps_->setSelectionMode(QAbstractItemView::SingleSelection);
    steps_->setShowGrid(false);
    steps_->setWordWrap(false);
    steps_->verticalHeader()->hide();
    steps_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    steps_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    steps_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    connect(steps_, &QTableWidget::cellClicked, this, [this](int r) { run_->goTo(r); });
    tape_ = new TapeWidget;
    run_ = new RunBar;

    auto * top = new QHBoxLayout;
    top->setContentsMargins(12, 12, 12, 4);
    top->setSpacing(6);
    top->addWidget(text_, 1);
    auto convert = [&](const QString & label, const QString & tip, core::Conversion (*f)(const std::string &))
    {
        auto * b = new QPushButton(label);
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, [=]
        {
            try
            {
                const core::Conversion c = f(regex().toStdString());
                emit machineProduced(c.machine, run_->input(), qs(c.report));
            }
            catch (const std::exception & e) { run_->showError(QString::fromUtf8(e.what())); }
        });
        top->addWidget(b);
    };
    convert(tr("To NFA"), tr("Thompson's construction"), core::regex_to_nfa);
    convert(tr("To minimal DFA"), tr("Thompson, subset construction, minimization"), core::regex_to_dfa);

    auto * below = new QVBoxLayout;
    below->setContentsMargins(14, 0, 12, 8);
    below->addWidget(error_);

    auto * split = new QSplitter;
    split->addWidget(tree_);
    split->addWidget(steps_);
    split->setSizes({500, 600});
    split->setChildrenCollapsible(false);
    auto * middle = new QVBoxLayout;
    middle->setContentsMargins(12, 0, 12, 0);
    middle->addWidget(split);

    auto * box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    box->addLayout(top);
    box->addLayout(below);
    box->addLayout(middle, 1);
    box->addWidget(tape_);
    box->addWidget(run_);

    connect(text_, &QLineEdit::textChanged, this, &RegexTab::textChanged);
    connect(text_, &QLineEdit::returnPressed, run_, &RunBar::run);
    connect(run_, &RunBar::runRequested, this, &RegexTab::compute);
    connect(run_, &RunBar::stepChanged, this, &RegexTab::showStep);
    loadExample(0);
}

QString RegexTab::regex() const { return text_->text(); }

void RegexTab::setModified(bool on)
{
    if (modified_ == on) return;
    modified_ = on;
    emit modifiedChanged();
}

void RegexTab::textChanged()
{
    setModified(true);
    run_->reset();
    core::Tree tree;
    QString message = tr("| means or, * + ? repeat, () is ε, \\ before a character takes it literally, "
                         "<word> is one symbol");
    bool bad = false;
    try { if (!regex().trimmed().isEmpty()) tree = core::regex_tree(regex().toStdString()); }
    catch (const std::exception & e) { message = QString::fromUtf8(e.what()); bad = true; }
    error_->setText(message);
    error_->setStyleSheet(QString("color: %1;").arg((bad ? theme::BAD : theme::MUTED).name()));
    tree_->setTree(tree);
}

void RegexTab::setRegex(const QString & text, const QString & input)
{
    // selecting and inserting (rather than setText) keeps the undo history
    text_->selectAll();
    text_->insert(text);
    run_->setInput(input);
}

void RegexTab::start(const QString & text, const QString & input)
{
    text_->setText(text);
    textChanged();
    run_->setInput(input);
    setModified(false);
}

void RegexTab::compute()
{
    try { result_ = core::run_regex(regex().toStdString(), run_->input().toStdString()); }
    catch (const std::exception & e)
    {
        run_->showError(QString::fromUtf8(e.what()));
        return;
    }
    const int n = int(result_.steps.size());
    steps_->setRowCount(n);
    for (int i = 0; i < n; ++i)
    {
        const core::RegexStep & s = result_.steps[i];
        const QStringList cells{QString::number(i), i > 0 ? qs(result_.input[s.consumed - 1]) : QString(),
                                qs(s.rest), s.nullable ? tr("yes") : tr("no")};
        for (int c = 0; c < cells.size(); ++c)
        {
            auto * item = new QTableWidgetItem(cells[c]);
            item->setToolTip(cells[c]);
            steps_->setItem(i, c, item);
        }
        steps_->item(i, 2)->setFont(theme::mono(11));
    }
    run_->load(n, result_.accepted ? core::Verdict::ACCEPTED : core::Verdict::REJECTED, qs(result_.summary));
}

void RegexTab::showStep(int index, int msec)
{
    if (index < 0)
    {
        steps_->setRowCount(0);
        tape_->clear();
        return;
    }
    const core::RegexStep & s = result_.steps[index];
    tape_->showInput(qlist(result_.input), s.consumed, qs(s.rest), msec);
    steps_->selectRow(index);
    steps_->scrollToItem(steps_->item(index, 0));
}

void RegexTab::undo() { text_->undo(); }
void RegexTab::redo() { text_->redo(); }
void RegexTab::newDocument() { start(QString(), QString()); }

QJsonObject RegexTab::save() const { return {{"regex", regex()}, {"input", run_->input()}}; }

void RegexTab::load(const QJsonObject & o)
{
    if (!o["regex"].isString()) throw std::runtime_error("The file has no regular expression.");
    start(o["regex"].toString(), o["input"].toString());
}

QStringList RegexTab::exampleTitles() const
{
    QStringList l;
    for (const auto & ex : core::regex_examples()) l << qs(ex.title);
    return l;
}

void RegexTab::loadExample(int i)
{
    const auto ex = core::regex_examples().at(i);
    start(qs(ex.text), qs(ex.input));
}
