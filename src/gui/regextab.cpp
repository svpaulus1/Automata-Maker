#include "regextab.h"
#include "examples.h"
#include "steptable.h"
#include "tape.h"
#include "theme.h"
#include "treeview.h"

#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTabWidget>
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
    shorthand_ = new QCheckBox(tr("Shorthand"));
    shorthand_->setObjectName("shorthand");
    shorthand_->setToolTip(tr("On:  \\d, [a-z], {3}, . and ^ $ mean the same as in most programming languages.\n"
                              "Off:  the notation of the textbooks, where . [ ] { } ^ $ are ordinary symbols."));
    error_ = new QLabel;
    error_->setObjectName("hint");
    error_->setTextFormat(Qt::PlainText);
    error_->setWordWrap(true);
    tree_ = new TreeView(tr("The syntax tree of the expression appears here."));
    steps_ = new StepTable({tr("Step"), tr("Read"), tr("What may still follow"), tr("Can stop here")}, 2);
    connect(steps_, &StepTable::stepClicked, this, [this](int step) { run_->goTo(step); });
    description_ = newDescriptionBox();
    info_ = new QTabWidget;
    info_->addTab(steps_, tr("Steps"));
    info_->addTab(description_, tr("Description"));
    tape_ = new TapeWidget;
    run_ = new RunBar;

    auto * top = new QHBoxLayout;
    top->setContentsMargins(12, 12, 12, 4);
    top->setSpacing(6);
    top->addWidget(text_, 1);
    top->addWidget(shorthand_);
    top->addSpacing(6);
    auto convert = [&](const QString & label, const QString & tip, core::Conversion (*f)(const std::string &, bool))
    {
        auto * b = new QPushButton(label);
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, [=]
        {
            try
            {
                core::Conversion c = f(regex().toStdString(), shorthand_->isChecked());
                c.machine.description = description_->toPlainText().toStdString();
                QString input = run_->input();
                if (shorthand_->isChecked()) input.replace(" ", qs(core::SPACE));   // a symbol like any other
                emit machineProduced(c.machine, input, qs(c.report));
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
    split->addWidget(info_);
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

    connect(text_, &QLineEdit::textChanged, this, [this](const QString & t)
    {
        // undo and redo of setRegex() also change the notation
        if (!before_.isEmpty() && (t == before_ || t == after_)) shorthand_->setChecked(t == before_);
        textChanged();
    });
    connect(shorthand_, &QCheckBox::clicked, this, &RegexTab::textChanged);
    connect(description_, &QPlainTextEdit::textChanged, this, [this] { setModified(true); });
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
    const bool shorthand = shorthand_->isChecked();
    QString message = shorthand
        ? tr("\\d is a digit, \\w a letter, digit or _, \\s a space, . any character, [a-z] one of these, {3} three times. "
             "\\ before other characters takes them literally. Press F1 for more.")
        : tr("| means or, * + ? repeat, ~ is ε, the empty string, \\ before a character "
             "takes it literally, <word> is one symbol. Press F1 for more.");
    QColor color = theme::MUTED;
    std::string note;
    try { if (!regex().trimmed().isEmpty()) tree = core::regex_tree(regex().toStdString(), shorthand, &note); }
    catch (const std::exception & e) { note = e.what(); color = theme::BAD; }
    if (!note.empty()) message = qs(note);
    if (!shorthand && core::looks_like_shorthand(regex().toStdString()))
    {
        message = tr("This looks like shorthand. Tick Shorthand to give \\d, [a-z], {3}, ^ and $ their usual meaning; "
                     "without it they are ordinary symbols.");
        color = theme::PRIMARY;
    }
    error_->setText(message);
    error_->setStyleSheet(QString("color: %1;").arg(color.name()));
    tree_->setTree(tree);
}

void RegexTab::setRegex(const QString & text, const QString & input, const QString & description)
{
    before_ = shorthand_->isChecked() ? regex() : QString();
    after_ = text;
    shorthand_->setChecked(false);
    // selecting and inserting (rather than setText) keeps the undo history
    text_->selectAll();
    text_->insert(text);
    description_->selectAll();
    description_->insertPlainText(description);
    run_->setInput(input);
}

void RegexTab::start(const QString & text, bool shorthand, const QString & input, const QString & description)
{
    before_ = after_ = QString();
    shorthand_->setChecked(shorthand);
    text_->setText(text);
    textChanged();
    run_->setInput(input);
    description_->setPlainText(description);
    info_->setCurrentWidget(description.isEmpty() ? static_cast< QWidget * >(steps_) : description_);
    setModified(false);
}

void RegexTab::compute()
{
    try { result_ = core::run_regex(regex().toStdString(), run_->input().toStdString(), shorthand_->isChecked()); }
    catch (const std::exception & e)
    {
        run_->showError(QString::fromUtf8(e.what()));
        return;
    }
    const int n = int(result_.steps.size());
    QList< QStringList > rows;
    for (int i = 0; i < n; ++i)
    {
        const core::RegexStep & s = result_.steps[i];
        rows << QStringList{QString::number(i), i > 0 ? qs(result_.input[s.consumed - 1]) : QString(),
                            qs(s.rest), s.nullable ? tr("yes") : tr("no")};
    }
    steps_->setRows(rows);
    info_->setCurrentWidget(steps_);
    for (int i = 0; i < n; ++i) steps_->table()->item(i, 2)->setFont(theme::mono(11));
    run_->load(n, result_.accepted ? core::Verdict::ACCEPTED : core::Verdict::REJECTED, qs(result_.summary));
}

void RegexTab::showStep(int index, int msec)
{
    if (index < 0)
    {
        steps_->clear();
        tape_->clear();
        return;
    }
    const core::RegexStep & s = result_.steps[index];
    tape_->showInput(qlist(result_.input), s.consumed, qs(s.rest), msec);
    steps_->showStep(index);
}

void RegexTab::undo() { if (description_->hasFocus()) description_->undo(); else text_->undo(); }
void RegexTab::redo() { if (description_->hasFocus()) description_->redo(); else text_->redo(); }
void RegexTab::newDocument() { start(QString(), false, QString(), QString()); }

QJsonObject RegexTab::save() const
{
    QJsonObject o{{"regex", regex()}, {"input", run_->input()}, {"description", description_->toPlainText()}};
    if (shorthand_->isChecked())
    {
        o["shorthand"] = true;
        o["version"] = 3;                       // version 0.3 of the app would read \d as the letter d
    }
    return o;
}

void RegexTab::load(const QJsonObject & o)
{
    if (!o["regex"].isString()) throw std::runtime_error("The file has no regular expression.");
    start(o["regex"].toString(), o["shorthand"].toBool(), o["input"].toString(), o["description"].toString());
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
    start(qs(ex.text), ex.shorthand, qs(ex.input), qs(ex.description));
}
