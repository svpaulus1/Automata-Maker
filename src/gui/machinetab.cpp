#include "machinetab.h"
#include "canvas.h"
#include "examples.h"
#include "layout.h"
#include "steptable.h"
#include "storage.h"
#include "tape.h"
#include "theme.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDrag>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTabWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using core::Kind;

namespace
{
    QString qs(const std::string & s) { return QString::fromStdString(s); }

    QStringList qlist(const std::vector< std::string > & v)
    {
        QStringList l;
        for (const std::string & s : v) l << qs(s);
        return l;
    }

    // A state that can be dragged onto the canvas (or clicked).
    class Chip : public QToolButton
    {
    public:
        Chip(const QString & text, bool accepting) : accepting_(accepting)
        {
            setText(text);
            setIcon(picture(18));
            setIconSize(QSize(18, 18));
            setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            setCursor(Qt::OpenHandCursor);
            setToolTip(QObject::tr("Drag onto the canvas, or click to add one"));
        }

    protected:
        void mousePressEvent(QMouseEvent * e) override
        {
            start_ = e->position().toPoint();
            QToolButton::mousePressEvent(e);
        }

        void mouseMoveEvent(QMouseEvent * e) override
        {
            if (!(e->buttons() & Qt::LeftButton)
                || (e->position().toPoint() - start_).manhattanLength() < 8) return;
            auto * mime = new QMimeData;
            mime->setData(Canvas::MIME, accepting_ ? "accepting" : "state");
            auto * drag = new QDrag(this);
            drag->setMimeData(mime);
            const QPixmap pm = picture(56);
            drag->setPixmap(pm);
            drag->setHotSpot(QPoint(28, 28));
            setDown(false);
            drag->exec(Qt::CopyAction);
        }

    private:
        QPixmap picture(int size) const
        {
            QPixmap pm(size * 2, size * 2);
            pm.setDevicePixelRatio(2);
            pm.fill(Qt::transparent);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(theme::INK, 1.8));
            p.setBrush(theme::PAPER);
            const QRectF r(1.5, 1.5, size - 3, size - 3);
            p.drawEllipse(r);
            const qreal d = size / 7.0;
            if (accepting_) p.drawEllipse(r.adjusted(d, d, -d, -d));
            return pm;
        }

        bool accepting_;
        QPoint start_;
    };

    QString stackText(const std::vector< std::string > & stack)
    {
        return stack.empty() ? QObject::tr("empty") : qs(core::word_text(stack));
    }

    // Why a branch of a PDA goes no further; empty if it does.
    QString endText(core::Branch::End end)
    {
        switch (end)
        {
            case core::Branch::GOES_ON: break;
            case core::Branch::ACCEPTS: return QObject::tr("accepts");
            case core::Branch::REJECTS: return QObject::tr("rejects");
            case core::Branch::STUCK:   return QObject::tr("stuck");
            case core::Branch::REPEATS: return QObject::tr("repeats");
        }
        return QString();
    }

    QLabel * heading(const QString & text)
    {
        auto * l = new QLabel(text);
        l->setObjectName("heading");
        return l;
    }
}

//=============================================================================
// Undo: every change remembers the whole machine before and after
//=============================================================================
class MachineTab::Change : public QUndoCommand
{
public:
    Change(MachineTab * tab, const core::Machine & before, const core::Machine & after, const QString & what)
        : QUndoCommand(what), tab_(tab), before_(before), after_(after)
    {
    }
    void undo() override { tab_->apply(before_); }
    void redo() override { tab_->apply(after_); }

    // typing a description is one change, not one for every letter
    int id() const override { return onlyDescription() ? 1 : -1; }
    bool mergeWith(const QUndoCommand * next) override
    {
        after_ = static_cast< const Change * >(next)->after_;
        setObsolete(before_ == after_);
        return true;
    }

private:
    bool onlyDescription() const
    {
        core::Machine m = before_;
        m.description = after_.description;
        return m == after_;
    }

    MachineTab * tab_;
    core::Machine before_, after_;
};

//=============================================================================
// Construction
//=============================================================================
MachineTab::MachineTab(Kind kind, QWidget * parent) : DocumentTab(parent), kind_(kind)
{
    canvas_ = new Canvas(kind);
    problems_ = new QLabel;
    problems_->setWordWrap(true);
    problems_->setTextFormat(Qt::PlainText);
    problems_->setContentsMargins(12, 6, 12, 6);
    tape_ = new TapeWidget;
    run_ = new RunBar;

    auto * drawing = new QWidget;
    auto * row = new QHBoxLayout;
    row->setSpacing(0);
    row->addWidget(canvas_, 1);
    if (kind == Kind::PDA)
    {
        row->addWidget(stack_ = new StackWidget);
        row->addWidget(branches_ = new BranchWidget);
        branches_->hide();
        connect(branches_, &BranchWidget::branchClicked, this, [this](int i) { chooseBranch(run_->index(), i); });
    }
    auto * left = new QVBoxLayout(drawing);
    left->setContentsMargins(0, 0, 0, 0);
    left->setSpacing(0);
    left->addWidget(buildToolbar());
    left->addLayout(row, 1);
    left->addWidget(problems_);

    auto * split = new QSplitter;
    split->addWidget(drawing);
    split->addWidget(buildSide());
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 0);
    split->setSizes({860, 400});
    split->setChildrenCollapsible(false);

    auto * box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    box->addWidget(split, 1);
    box->addWidget(tape_);
    box->addWidget(run_);

    connect(canvas_, &Canvas::changed, this, [this](const QString & what) { push(canvas_->machine(), what); });
    connect(run_, &RunBar::runRequested, this, &MachineTab::compute);
    connect(run_, &RunBar::stepChanged, this, &MachineTab::showStep);
    connect(&undo_, &QUndoStack::cleanChanged, this, &DocumentTab::modifiedChanged);

    loadExample(0);
}

QWidget * MachineTab::buildToolbar()
{
    auto * bar = new QWidget;
    auto * row = new QHBoxLayout(bar);
    row->setContentsMargins(12, 8, 12, 8);
    row->setSpacing(6);

    for (bool accepting : {false, true})
    {
        auto * chip = new Chip(accepting ? tr("Accepting state") : tr("State"), accepting);
        connect(chip, &QToolButton::clicked, this, [=] { canvas_->addStateInView(accepting); });
        row->addWidget(chip);
    }
    row->addSpacing(14);

    auto * select = new QToolButton, * connect_mode = new QToolButton;
    select->setText(tr("Select"));
    select->setToolTip(tr("Drag states to move them. Drag from a state's edge to connect it."));
    connect_mode->setText(tr("Connect"));
    connect_mode->setToolTip(tr("Drag from one state to another. Drag out and back for a self-loop."));
    auto * modes = new QButtonGroup(this);
    modes->addButton(select, Canvas::SELECT);
    modes->addButton(connect_mode, Canvas::CONNECT);
    for (QToolButton * b : {select, connect_mode}) { b->setCheckable(true); row->addWidget(b); }
    select->setChecked(true);
    connect(modes, &QButtonGroup::idClicked, this, [=](int id) { canvas_->setMode(Canvas::Mode(id)); });
    connect(canvas_, &Canvas::modeChanged, this, [=](int id) { modes->button(id)->setChecked(true); });
    row->addSpacing(14);

    auto tool = [&](const QString & text, const QString & tip, std::function< void() > action)
    {
        auto * b = new QToolButton;
        b->setText(text);
        b->setToolTip(tip);
        connect(b, &QToolButton::clicked, this, action);
        row->addWidget(b);
    };
    tool(tr("Arrange"), tr("Lay out the states automatically"), [this]
    {
        core::Machine m = canvas_->machine();
        core::auto_layout(m);
        push(m, tr("Arrange"));
        canvas_->fit();
    });
    tool(tr("Fit"), tr("Fit the machine to the window (Ctrl+wheel zooms)"), [this] { canvas_->fit(); });
    row->addStretch(1);
    return bar;
}

void MachineTab::addConversion(QGridLayout * grid, const QString & text, const QString & tip,
                               std::function< void() > action)
{
    auto * b = new QPushButton(text);
    b->setToolTip(tip);
    connect(b, &QPushButton::clicked, this, [=]
    {
        try { action(); }
        catch (const std::exception & e) { run_->showError(QString::fromUtf8(e.what())); }
    });
    const int n = grid->count();
    grid->addWidget(b, n / 2, n % 2);
}

QWidget * MachineTab::buildSide()
{
    auto * side = new QWidget;
    side->setMinimumWidth(300);
    auto * box = new QVBoxLayout(side);
    box->setContentsMargins(8, 10, 12, 4);
    box->setSpacing(8);

    // conversions
    auto * grid = new QGridLayout;
    grid->setSpacing(6);
    auto here = [this](core::Conversion (*convert)(const core::Machine &))
    {
        return [this, convert]
        {
            const core::Conversion c = convert(canvas_->machine());
            replaceMachine(c.machine, run_->input(), qs(c.report));
        };
    };
    auto elsewhere = [this](core::Conversion (*convert)(const core::Machine &))
    {
        return [this, convert]
        {
            const core::Conversion c = convert(canvas_->machine());
            emit machineProduced(c.machine, run_->input(), qs(c.report));
        };
    };
    auto to_regex = [this]
    {
        emit regexProduced(qs(core::fa_to_regex(canvas_->machine())), run_->input(),
                           description_->toPlainText());
    };

    if (kind_ == Kind::DFA)
    {
        addConversion(grid, tr("To NFA"), tr("Open this DFA in the NFA tab"), elsewhere(core::dfa_to_nfa));
        addConversion(grid, tr("To regex"), tr("State elimination"), to_regex);
        addConversion(grid, tr("Minimize"), tr("Merge equivalent states (Hopcroft)"), here(core::minimize));
        addConversion(grid, tr("Complement"), tr("Accept exactly the words this DFA rejects"), here(core::complement));
        addConversion(grid, tr("Add trap state"), tr("Draw the state that missing moves go to"), here(core::complete));
    }
    if (kind_ == Kind::NFA)
    {
        addConversion(grid, tr("To DFA"), tr("Subset construction"), elsewhere(core::nfa_to_dfa));
        addConversion(grid, tr("To regex"), tr("State elimination"), to_regex);
    }
    if (kind_ == Kind::PDA)
        addConversion(grid, tr("To grammar"), tr("A grammar that generates the words this PDA accepts (triple construction)"),
                      [this]
        {
            const core::GrammarText g = core::pda_to_grammar(canvas_->machine());
            emit grammarProduced(qs(g.text), run_->input(), description_->toPlainText(), qs(g.report));
        });
    addConversion(grid, tr("Rename states"), tr("Call the states q0, q1, ... starting at the start state"),
                  here(core::renumber));
    box->addWidget(heading(kind_ == Kind::TM ? tr("Tools") : tr("Convert")));
    box->addLayout(grid);

    // settings
    auto * form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    form->setVerticalSpacing(6);
    alphabet_ = new QLineEdit;
    alphabet_->setToolTip(kind_ == Kind::TM ? tr("Input symbols, e.g. a, b or 0..9. Empty: every tape symbol except the blank.")
                                            : tr("Extra input symbols, besides the ones on the arrows, e.g. a, b or 0..9."));
    form->addRow(kind_ == Kind::TM ? tr("Input alphabet") : tr("Extra symbols"), alphabet_);
    if (kind_ == Kind::PDA)
    {
        form->addRow(tr("Stack starts with"), bottom_ = new QLineEdit);
        accept_ = new QComboBox;
        accept_->addItems({tr("final state"), tr("empty stack")});
        form->addRow(tr("Accept by"), accept_);
        connect(accept_, &QComboBox::activated, this, &MachineTab::settingsEdited);
        type_ = new QLabel;
        type_->setObjectName("determinism");
        type_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        form->addRow(tr("This PDA is"), type_);
        conflicts_ = new QLabel;
        conflicts_->setObjectName("hint");
        conflicts_->setTextFormat(Qt::PlainText);
        conflicts_->setWordWrap(true);
        form->addRow(conflicts_);
    }
    if (kind_ == Kind::TM) form->addRow(tr("Blank symbol"), blank_ = new QLineEdit);
    for (QLineEdit * e : {alphabet_, bottom_, blank_})
        if (e) connect(e, &QLineEdit::editingFinished, this, &MachineTab::settingsEdited);
    box->addWidget(heading(tr("Settings")));
    box->addLayout(form);

    // trace, definition, conversion report
    info_ = new QTabWidget;
    QStringList columns{tr("Step"), tr("State"), kind_ == Kind::TM ? tr("Tape") : tr("Unread")};
    if (kind_ == Kind::PDA) columns << tr("Stack");
    columns << tr("Move");
    steps_ = new StepTable(columns);
    connect(steps_, &StepTable::stepClicked, this, [this](int step, int row)
    {
        if (trace_.steps[step].branches.empty()) run_->goTo(step);
        else chooseBranch(step, row);
    });
    auto * steps_page = new QWidget;
    auto * steps_box = new QVBoxLayout(steps_page);
    steps_box->setContentsMargins(0, 8, 0, 0);
    if (kind_ == Kind::NFA)
    {
        detailed_ = new QCheckBox(tr("One move at a time"));
        detailed_->setToolTip(tr("Off: a step reads a symbol in all current states at once.\n"
                                 "On: every move is a step of its own. States with a dashed outline "
                                 "still have to read the symbol."));
    }
    if (kind_ == Kind::PDA)
    {
        detailed_ = new QCheckBox(tr("Show all guesses at once"));
        detailed_->setToolTip(tr("Off: one run of the PDA, an accepting one if there is one.\n"
                                 "On: all of its runs side by side, each with its own stack. "
                                 "Click one to see its route."));
    }
    if (detailed_)
    {
        steps_box->addWidget(detailed_);
        connect(detailed_, &QCheckBox::toggled, this, &MachineTab::viewChanged);
    }
    steps_box->addWidget(steps_, 1);

    auto text = [&]
    {
        auto * t = new QPlainTextEdit;
        t->setReadOnly(true);
        t->setFont(theme::mono());
        t->setLineWrapMode(QPlainTextEdit::NoWrap);
        return t;
    };
    definition_ = text();
    report_ = text();
    report_->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    info_->addTab(steps_page, tr("Steps"));
    info_->addTab(definition_, tr("Definition"));
    info_->addTab(description_ = newDescriptionBox(), tr("Description"));
    info_->addTab(report_, tr("Conversion"));
    info_->setTabVisible(info_->indexOf(report_), false);
    connect(description_, &QPlainTextEdit::textChanged, this, [this]
    {
        core::Machine m = canvas_->machine();
        m.description = description_->toPlainText().toStdString();
        push(m, tr("Edit description"));
    });
    box->addWidget(info_, 1);
    return side;
}

//=============================================================================
// The machine
//=============================================================================
const core::Machine & MachineTab::machine() const { return canvas_->machine(); }

QString MachineTab::latex(bool document) const
{
    const core::ArrowShapes shapes = canvas_->arrowShapes();
    return qs(document ? core::latex_document(machine(), shapes) : core::latex_picture(machine(), shapes));
}

void MachineTab::apply(const core::Machine & m)
{
    canvas_->setDescription(m.description);
    if (description_->toPlainText() != qs(m.description))
    {
        const QSignalBlocker quiet(description_);
        description_->setPlainText(qs(m.description));
    }
    current_.description = m.description;
    if (current_ == m) return;                  // nothing else changed

    // Moving states around does not change what the machine does, so a run
    // that is being looked at can stay.
    core::Machine old = current_;
    if (old.states.size() == m.states.size())
        for (std::size_t i = 0; i < m.states.size(); ++i)
        {
            old.states[i].x = m.states[i].x;
            old.states[i].y = m.states[i].y;
        }
    if (old != m) run_->reset();

    current_ = m;
    if (canvas_->machine() != m) canvas_->setMachine(m);

    alphabet_->setText(qs(core::alphabet_text(m.alphabet)));
    if (bottom_) bottom_->setText(qs(m.bottom));
    if (accept_) accept_->setCurrentIndex(m.empty_stack ? 1 : 0);
    if (blank_) blank_->setText(qs(m.blank));
    if (type_) showDeterminism();

    const auto problems = core::validate(m);
    problems_->setVisible(!problems.empty());
    if (!problems.empty())
    {
        const bool fatal = problems[0].fatal;
        problems_->setText(qs(problems[0].text));
        problems_->setStyleSheet(QString("QLabel { color: %1; background: %2; }")
                                     .arg((fatal ? theme::BAD : theme::MUTED).name(),
                                          (fatal ? theme::BAD_SOFT : theme::PANEL).name()));
    }
    try { definition_->setPlainText(qs(core::definition(m))); }
    catch (const std::exception & e) { definition_->setPlainText(QString::fromUtf8(e.what())); }
}

void MachineTab::showDeterminism()
{
    const QStringList conflicts = qlist(core::conflicts(current_));
    const bool yes = conflicts.isEmpty();
    type_->setText(yes ? tr("Deterministic") : tr("Nondeterministic"));
    type_->setStyleSheet(QString("QLabel { color: %1; background: %2; border-radius: 6px; padding: 2px 10px;"
                                 " font-weight: 600; }")
                             .arg((yes ? theme::GOOD : theme::ACTIVE_INK).name(),
                                  (yes ? theme::GOOD_SOFT : theme::WAITING).name()));
    const int shown = 2;
    QString text = tr("There is never more than one possible move.");
    if (!yes) text = tr("Two moves can be possible at once:") + "\n" + conflicts.mid(0, shown).join("\n");
    if (conflicts.size() > shown) text += "\n" + tr("and %1 more (hover to see them)").arg(conflicts.size() - shown);
    conflicts_->setText(text);
    conflicts_->setToolTip(conflicts.size() > shown ? conflicts.mid(0, 40).join("\n") : QString());
}

void MachineTab::push(const core::Machine & m, const QString & what)
{
    if (m == current_) return;
    undo_.push(new Change(this, current_, m, what));
}

void MachineTab::start(const core::Machine & m, const QString & input)
{
    undo_.clear();
    apply(m);
    run_->reset();                              // even if it is the same machine again
    canvas_->fit();
    run_->setInput(input);
    info_->setTabVisible(info_->indexOf(report_), false);
    info_->setCurrentIndex(m.description.empty() ? 0 : info_->indexOf(description_));
}

void MachineTab::replaceMachine(const core::Machine & m, const QString & input, const QString & report)
{
    push(m, tr("Convert"));
    if (run_->input() != input) run_->setInput(input);
    report_->setPlainText(report);
    info_->setTabVisible(info_->indexOf(report_), !report.isEmpty());
    if (!report.isEmpty()) info_->setCurrentWidget(report_);
    makeRoomForTabs(info_);
    canvas_->fit();
}

void MachineTab::settingsEdited()
{
    core::Machine m = canvas_->machine();
    m.alphabet = core::parse_alphabet(kind_, alphabet_->text().toStdString());
    auto symbol = [this](QLineEdit * e, std::string & value)
    {
        if (!e) return;
        const std::string s = e->text().simplified().remove(' ').toStdString();
        if (!s.empty() && (kind_ == Kind::TM || !core::is_epsilon(s))) value = s;
        e->setText(qs(value));
    };
    symbol(bottom_, m.bottom);
    symbol(blank_, m.blank);
    if (accept_) m.empty_stack = accept_->currentIndex() == 1;
    push(m, tr("Change settings"));
}

//=============================================================================
// Running
//=============================================================================
QString MachineTab::unread(int consumed) const
{
    return qs(core::word_text(std::vector< std::string >(trace_.input.begin() + consumed, trace_.input.end())));
}

void MachineTab::viewChanged()
{
    if (branches_)
    {
        stack_->setVisible(!detailed_->isChecked());
        branches_->setVisible(detailed_->isChecked());
        // once the canvas has its new size
        QMetaObject::invokeMethod(canvas_, &Canvas::fit, Qt::QueuedConnection);
    }
    if (run_->count() > 0) compute();
}

void MachineTab::compute()
{
    const core::View view = !detailed_ || !detailed_->isChecked() ? core::View::NORMAL
                            : kind_ == Kind::NFA ? core::View::SINGLE_MOVES : core::View::ALL_BRANCHES;
    try { trace_ = core::run(canvas_->machine(), run_->input().toStdString(), view); }
    catch (const std::exception & e)
    {
        run_->showError(QString::fromUtf8(e.what()));
        return;
    }

    route_.clear();
    const int n = int(trace_.steps.size());
    QList< QStringList > rows;
    QList< int > steps;
    for (int i = 0; i < n; ++i)
    {
        const core::Step & s = trace_.steps[i];
        for (const core::Branch & b : s.branches)
        {
            const QString end = endText(b.end), state = qs(canvas_->machine().state(b.state)->name);
            rows << QStringList{QString::number(i), end.isEmpty() ? state : tr("%1 (%2)").arg(state, end),
                                unread(b.consumed), stackText(b.stack), qs(b.move)};
            steps << i;
        }
        if (!s.branches.empty()) continue;

        QStringList cells{QString::number(i), qs(s.state)};
        if (kind_ == Kind::TM)
        {
            // the cell under the head in brackets
            QString tape;
            for (std::size_t c = 0; c < s.tape.size(); ++c)
                tape += long(c) + s.origin == s.head ? "[" + qs(s.tape[c]) + "]" : qs(s.tape[c]);
            cells << tape;
        }
        else cells << unread(s.consumed);
        if (kind_ == Kind::PDA) cells << stackText(s.stack);
        rows << (cells << qs(s.move));
        steps << i;
    }
    steps_->setRows(rows, steps);
    if (n > 0) info_->setCurrentIndex(0);

    QString summary = qs(trace_.summary);
    if (!trace_.output.empty()) summary += tr(" Final tape: %1").arg(qs(trace_.output));
    if (n == 0) tape_->showInput(qlist(trace_.input), 0, tr("not started"), 0);
    run_->load(n, trace_.verdict, summary);
}

// Show the route of a branch, or all branches again if it is shown already.
void MachineTab::chooseBranch(int step, int branch)
{
    const bool here = step == run_->index();
    if (here && step < int(route_.size()) && route_[step] == branch) route_.clear();
    else route_ = core::branch_route(trace_, step, branch);
    run_->goTo(step);
    if (here) showStep(step, 0);
}

// The chosen branch at this step, and how it got there.  False if none is
// chosen.  A branch is followed until it ends or has to guess again.
bool MachineTab::showBranch(int index, int msec)
{
    while (!route_.empty() && int(route_.size()) <= index)
    {
        const auto & next = trace_.steps[route_.size()].branches;
        auto comes_from = [this](const core::Branch & b) { return b.parent == route_.back(); };
        const auto it = std::find_if(next.begin(), next.end(), comes_from);
        if (std::count_if(next.begin(), next.end(), comes_from) == 1) route_.push_back(int(it - next.begin()));
        else route_.clear();
    }
    if (route_.empty()) return false;

    Route before;
    for (int i = 0; i < index; ++i)
    {
        const core::Branch & b = trace_.steps[i].branches[route_[i]];
        before.states.push_back(b.state);
        if (i > 0) before.moves.push_back(b.fired);
    }
    const core::Branch & b = trace_.steps[index].branches[route_[index]];
    core::Step s;
    s.active = {b.state};
    if (index > 0) s.fired = {b.fired};
    const core::Verdict verdict = b.end == core::Branch::ACCEPTS ? core::Verdict::ACCEPTED : core::Verdict::REJECTED;
    canvas_->showStep(s, msec, b.end == core::Branch::GOES_ON ? nullptr : &verdict, before);
    tape_->showInput(qlist(trace_.input), b.consumed, qs(canvas_->machine().state(b.state)->name), msec);
    steps_->showRoute(std::vector< int >(route_.begin(), route_.begin() + index + 1));
    return true;
}

void MachineTab::showStep(int index, int msec)
{
    if (index < 0)                              // the run was discarded
    {
        route_.clear();
        trace_ = core::Trace();
        steps_->clear();
        canvas_->clearStep();
        tape_->clear();
        if (stack_) stack_->clear();
        if (branches_) branches_->clear();
        return;
    }
    const core::Step & s = trace_.steps[index];
    const bool last = index + 1 == int(trace_.steps.size()), chosen = showBranch(index, msec);
    if (!chosen) canvas_->showStep(s, msec, last ? &trace_.verdict : nullptr);
    if (kind_ == Kind::TM)
        tape_->showTape(qlist(s.tape), s.origin, s.head, qs(canvas_->machine().blank), qs(s.state), msec);
    else if (!s.branches.empty())
    {
        QMap< int, int > heads;
        QList< BranchView > views;
        for (const core::Branch & b : s.branches)
        {
            ++heads[b.consumed];
            BranchView v;
            v.state = qs(canvas_->machine().state(b.state)->name);
            v.unread = b.consumed == int(trace_.input.size()) ? tr("all read") : unread(b.consumed);
            v.end = endText(b.end);
            v.stack = qlist(b.stack);
            v.accepts = b.end == core::Branch::ACCEPTS;
            views << v;
        }
        if (!chosen) tape_->showHeads(qlist(trace_.input), heads, msec);
        branches_->setBranches(views, chosen ? route_[index] : -1);
    }
    else tape_->showInput(qlist(trace_.input), s.consumed, qs(s.state), msec);
    if (stack_) stack_->setStack(qlist(s.stack), qlist(trace_.steps[std::max(index - 1, 0)].stack));
    if (!chosen) steps_->showStep(index);
}

//=============================================================================
// Documents
//=============================================================================
QString MachineTab::typeName() const { return QString(core::kind_name(kind_)).toLower(); }

void MachineTab::newDocument()
{
    core::Machine m;
    m.kind = kind_;
    start(m, QString());
}

QJsonObject MachineTab::save() const
{
    QJsonObject o = storage::to_json(canvas_->machine());
    o["input"] = run_->input();
    return o;
}

void MachineTab::load(const QJsonObject & o)
{
    start(storage::from_json(kind_, o), o["input"].toString());
}

QStringList MachineTab::exampleTitles() const
{
    QStringList l;
    for (const auto & ex : core::machine_examples(kind_)) l << qs(ex.title);
    return l;
}

void MachineTab::loadExample(int i)
{
    const auto ex = core::machine_examples(kind_).at(i);
    start(ex.machine, qs(ex.input));
}
