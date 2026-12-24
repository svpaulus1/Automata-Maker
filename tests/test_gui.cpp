//=============================================================================
// test_gui.cpp -- GoogleTest tests that use the real window the way a user
// does: mouse, keyboard, drops and buttons.
//=============================================================================
#include "canvas.h"
#include "grammartab.h"
#include "help.h"
#include "machinetab.h"
#include "mainwindow.h"
#include "regextab.h"
#include "steptable.h"
#include "storage.h"
#include "tape.h"
#include "theme.h"
#include "treeview.h"

#include <gtest/gtest.h>

#include <functional>

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QHeaderView>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QScrollBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>

using core::Kind;

class Gui : public ::testing::Test
{
protected:
    void SetUp() override
    {
        window.show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        QCoreApplication::processEvents();
    }

    // An empty canvas of the given kind, in front.
    Canvas * blank(Kind kind)
    {
        show(window.machineTab(kind));
        window.machineTab(kind)->newDocument();
        QCoreApplication::processEvents();
        return canvas(kind);
    }

    Canvas * canvas(Kind kind) { return window.machineTab(kind)->canvas(); }

    void show(QWidget * tab)
    {
        window.findChild< QTabWidget * >("modes")->setCurrentWidget(tab);
        QCoreApplication::processEvents();
    }

    static void drop(Canvas * c, const QPoint & at, const char * what)
    {
        QMimeData mime;
        mime.setData(Canvas::MIME, what);
        QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(c->viewport(), &enter);
        EXPECT_TRUE(enter.isAccepted());
        QDropEvent e(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(c->viewport(), &e);
    }

    static void drag(Canvas * c, const QPoint & from, const QPoint & to)
    {
        QTest::mousePress(c->viewport(), Qt::LeftButton, {}, from);
        for (int i = 1; i <= 5; ++i)
        {
            QMouseEvent move(QEvent::MouseMove, from + (to - from) * i / 5.0,
                             c->viewport()->mapToGlobal(from + (to - from) * i / 5.0),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(c->viewport(), &move);
        }
        QTest::mouseRelease(c->viewport(), Qt::LeftButton, {}, to);
    }

    // The text box that opens for labels and names.
    static QPlainTextEdit * editor(Canvas * c) { return c->findChild< QPlainTextEdit * >(); }

    static void type(Canvas * c, const QString & text, Qt::Key end = Qt::Key_Return)
    {
        ASSERT_TRUE(editor(c)->isVisible());
        QTest::keyClicks(editor(c), text);
        QTest::keyClick(editor(c), end);
    }

    // what is written at an arrow
    static std::string label(Canvas * c, int from, int to)
    {
        const core::Machine & m = c->machine();
        const core::Edge * e = m.edge(from, to);
        if (!e) return "(none)";
        std::vector< std::string > rules;
        for (const core::Rule & r : e->rules) rules.push_back(core::rule_text(m.kind, r));
        return core::join(rules, m.kind == Kind::DFA || m.kind == Kind::NFA ? ", " : "\n");
    }

    void press(const QString & text)
    {
        for (QPushButton * b : window.currentTab()->findChildren< QPushButton * >())
            if (b->text() == text) { QTest::mouseClick(b, Qt::LeftButton); return; }
        FAIL() << "no button " << text.toStdString();
    }

    // Use a menu entry that opens a dialog, and do something with the dialog.
    // The dialog has to be closed again.
    void menu(const QString & text, std::function< void(QDialog *) > in_dialog)
    {
        bool found = false;
        QTimer::singleShot(0, [&]
        {
            auto * d = qobject_cast< QDialog * >(QApplication::activeModalWidget());
            ASSERT_TRUE(d) << "no dialog";
            in_dialog(d);
        });
        for (QAction * m : window.menuBar()->actions())
            for (QAction * action : m->menu()->actions())
                if (action->text() == text) { found = true; action->trigger(); }
        ASSERT_TRUE(found) << "no menu entry " << text.toStdString();
    }

    // Skip to the result of running the current tab on input.
    std::string verdict(const QString & input)
    {
        RunBar * r = window.currentTab()->runBar();
        r->setInput(input);
        r->toEnd();
        return r->verdictText().toStdString();
    }

    MainWindow window;
};

//-----------------------------------------------------------------------------
// Drawing
//-----------------------------------------------------------------------------
TEST_F(Gui, DropAndDoubleClickAddStates)
{
    Canvas * c = blank(Kind::DFA);
    drop(c, {200, 200}, "state");
    drop(c, {400, 200}, "accepting");
    QTest::mouseDClick(c->viewport(), Qt::LeftButton, {}, {300, 350});
    const core::Machine & m = c->machine();
    ASSERT_EQ(m.states.size(), 3u);
    EXPECT_FALSE(m.states[0].accepting);
    EXPECT_TRUE(m.states[1].accepting);
    EXPECT_EQ(m.start, m.states[0].id);
    EXPECT_LE((c->statePoint(1) - QPoint(400, 200)).manhattanLength(), 2);
    EXPECT_LE((c->statePoint(2) - QPoint(300, 350)).manhattanLength(), 2);
}

TEST_F(Gui, DrawAndRunACompleteDfa)
{
    Canvas * c = blank(Kind::DFA);                          // even number of a's
    drop(c, {200, 200}, "accepting");
    drop(c, {420, 200}, "state");
    drag(c, c->statePoint(0, true), c->statePoint(1));
    type(c, "a");
    drag(c, c->statePoint(1, true), c->statePoint(0));
    type(c, "a");
    EXPECT_EQ(label(c, 0, 1), "a");
    EXPECT_EQ(label(c, 1, 0), "a");

    // self-loops: out of the state and back in
    for (int q : {0, 1})
    {
        const QPoint p = c->statePoint(q);
        QTest::mousePress(c->viewport(), Qt::LeftButton, {}, c->statePoint(q, true));
        QMouseEvent out(QEvent::MouseMove, p + QPoint(0, 90), c->viewport()->mapToGlobal(p + QPoint(0, 90)),
                        Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(c->viewport(), &out);
        QTest::mouseRelease(c->viewport(), Qt::LeftButton, {}, p);
        type(c, "b, c");
        EXPECT_EQ(label(c, q, q), "b, c");
    }
    EXPECT_EQ(verdict("abcab"), "Accepted");
    EXPECT_EQ(verdict("abc"), "Rejected");
    EXPECT_EQ(verdict(""), "Accepted");
}

TEST_F(Gui, ConnectingToEmptyCanvasAddsAState)
{
    Canvas * c = blank(Kind::NFA);
    drop(c, {200, 200}, "state");
    drag(c, c->statePoint(0, true), {400, 260});
    ASSERT_EQ(c->machine().states.size(), 2u);
    type(c, "", Qt::Key_Return);                            // blank reads nothing
    EXPECT_EQ(label(c, 0, 1), "ε");

    // shown as ε, edited as ~
    QTest::mouseDClick(c->viewport(), Qt::LeftButton, {}, c->edgePoint(0, 1));
    EXPECT_EQ(editor(c)->toPlainText().toStdString(), "~");
    editor(c)->selectAll();
    type(c, "a, ~");
    EXPECT_EQ(label(c, 0, 1), "a, ε");
}

TEST_F(Gui, ConnectModeDragsFromTheMiddle)
{
    Canvas * c = blank(Kind::TM);
    drop(c, {200, 200}, "state");
    drop(c, {420, 200}, "accepting");
    c->setMode(Canvas::CONNECT);
    drag(c, c->statePoint(0), c->statePoint(1));
    type(c, "0 -> 1, R; 1 -> 0, R");
    EXPECT_EQ(label(c, 0, 1), "0 → 1, R\n1 → 0, R");
    QTest::keyClick(c, Qt::Key_Escape);
    EXPECT_EQ(c->mode(), Canvas::SELECT);
}

TEST_F(Gui, DraggingTheMiddleMovesAndUndoRestores)
{
    Canvas * c = blank(Kind::DFA);
    drop(c, {200, 200}, "state");
    drag(c, {200, 200}, {330, 280});
    EXPECT_LE((c->statePoint(0) - QPoint(330, 280)).manhattanLength(), 3);
    EXPECT_TRUE(c->machine().edges.empty());
    DocumentTab * tab = window.currentTab();
    tab->undo();
    EXPECT_LE((c->statePoint(0) - QPoint(200, 200)).manhattanLength(), 3);
    tab->undo();
    EXPECT_TRUE(c->machine().states.empty());
    EXPECT_FALSE(tab->isModified());
    tab->redo();
    tab->redo();
    EXPECT_LE((c->statePoint(0) - QPoint(330, 280)).manhattanLength(), 3);
    EXPECT_TRUE(tab->isModified());
}

TEST_F(Gui, EditorRejectsInvalidTextAndEscapeCancels)
{
    Canvas * c = blank(Kind::PDA);
    drop(c, {200, 200}, "state");
    drop(c, {420, 200}, "state");
    drag(c, c->statePoint(0, true), c->statePoint(1));
    type(c, "nonsense");
    EXPECT_TRUE(editor(c)->isVisible());                    // still open
    EXPECT_EQ(label(c, 0, 1), "(none)");
    editor(c)->selectAll();
    type(c, "a, Z -> A Z");
    EXPECT_FALSE(editor(c)->isVisible());
    EXPECT_EQ(label(c, 0, 1), "a, Z → AZ");

    QTest::mouseDClick(c->viewport(), Qt::LeftButton, {}, c->edgePoint(0, 1));
    EXPECT_EQ(editor(c)->toPlainText().toStdString(), "a, Z → AZ");
    type(c, "b, Z -> Z", Qt::Key_Escape);
    EXPECT_EQ(label(c, 0, 1), "a, Z → AZ");
}

TEST_F(Gui, RenameAndDelete)
{
    Canvas * c = blank(Kind::DFA);
    drop(c, {200, 200}, "state");
    drop(c, {420, 200}, "state");
    drag(c, c->statePoint(0, true), c->statePoint(1));
    type(c, "a");
    QTest::mouseDClick(c->viewport(), Qt::LeftButton, {}, c->statePoint(0));
    type(c, "q1");                                          // taken
    EXPECT_TRUE(editor(c)->isVisible());
    editor(c)->selectAll();
    type(c, "begin");
    EXPECT_EQ(c->machine().state(0)->name, "begin");
    QTest::mouseClick(c->viewport(), Qt::LeftButton, {}, c->statePoint(1));
    QTest::keyClick(c, Qt::Key_Delete);
    EXPECT_EQ(c->machine().states.size(), 1u);
    EXPECT_TRUE(c->machine().edges.empty());
    window.currentTab()->undo();
    EXPECT_EQ(label(c, 0, 1), "a");
}

TEST_F(Gui, ClickingElsewhereSavesTheLabelAndMovesOn)
{
    Canvas * c = blank(Kind::DFA);
    drop(c, {200, 200}, "state");
    drop(c, {420, 200}, "state");
    window.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&window));
    drag(c, c->statePoint(0, true), c->statePoint(1));
    QTest::keyClicks(editor(c), "a");
    auto * input = window.currentTab()->findChild< QLineEdit * >("input");
    QTest::mouseClick(input, Qt::LeftButton);
    EXPECT_FALSE(editor(c)->isVisible());
    EXPECT_EQ(label(c, 0, 1), "a");
    EXPECT_TRUE(input->hasFocus());
}

//-----------------------------------------------------------------------------
// Running
//-----------------------------------------------------------------------------
TEST_F(Gui, PlaybackReachesTheVerdict)
{
    show(window.machineTab(Kind::TM));
    window.machineTab(Kind::TM)->loadExample(0);
    RunBar * r = window.currentTab()->runBar();
    r->setSpeed(10);
    press("Run");
    EXPECT_TRUE(r->isPlaying());
    EXPECT_EQ(r->index(), 0);
    EXPECT_EQ(r->verdictText().toStdString(), "");          // not given away
    ASSERT_TRUE(QTest::qWaitFor([&] { return !r->isPlaying(); }, 10000));
    EXPECT_EQ(r->index(), r->count() - 1);
    EXPECT_EQ(r->verdictText().toStdString(), "Accepted");
}

TEST_F(Gui, SteppingAndEditing)
{
    show(window.machineTab(Kind::DFA));
    window.machineTab(Kind::DFA)->loadExample(0);           // input 10010
    auto * table = window.currentTab()->findChild< QTableWidget * >();
    RunBar * r = window.currentTab()->runBar();
    r->stepForward();                                       // computes the run
    EXPECT_EQ(r->index(), 0);
    EXPECT_EQ(table->rowCount(), 6);
    r->stepForward();
    r->stepForward();
    EXPECT_EQ(r->index(), 2);
    EXPECT_EQ(table->item(2, 1)->text().toStdString(), "r2");
    r->stepBack();
    EXPECT_EQ(r->index(), 1);
    emit table->cellClicked(4, 0);
    EXPECT_EQ(r->index(), 4);

    // an edit makes the run stale
    canvas(Kind::DFA)->addStateInView(false);
    EXPECT_EQ(r->count(), 0);
    EXPECT_EQ(table->rowCount(), 0);
}

TEST_F(Gui, MovingAStateKeepsThePausedRun)
{
    Canvas * c = canvas(Kind::DFA);
    show(window.machineTab(Kind::DFA));
    RunBar * r = window.currentTab()->runBar();
    r->stepForward();
    r->stepForward();
    ASSERT_EQ(r->index(), 1);
    drag(c, c->statePoint(1), c->statePoint(1) + QPoint(20, 60));
    EXPECT_TRUE(window.currentTab()->isModified());
    EXPECT_EQ(r->index(), 1);
    window.currentTab()->undo();
    EXPECT_EQ(r->index(), 1);
}

TEST_F(Gui, ProblemsAreReportedNotThrown)
{
    blank(Kind::DFA);
    EXPECT_EQ(verdict("a"), "Cannot run");
    show(window.regexTab());
    window.regexTab()->setRegex("(a", "a");
    window.regexTab()->runBar()->run();
    EXPECT_EQ(window.regexTab()->runBar()->verdictText().toStdString(), "Cannot run");
    press("To NFA");
    EXPECT_EQ(window.currentTab(), window.regexTab());      // nothing converted
}

TEST_F(Gui, TabsAreInOrder)
{
    auto * tabs = window.findChild< QTabWidget * >("modes");
    QStringList titles, types;
    for (int t = 0; t < tabs->count(); ++t)
    {
        titles << tabs->tabText(t);
        types << static_cast< DocumentTab * >(tabs->widget(t))->typeName();
    }
    EXPECT_EQ(titles.join(", ").toStdString(), "DFA, NFA, Regex, Grammar (CFG), PDA, Turing machine");
    EXPECT_EQ(types.join(", ").toStdString(), "dfa, nfa, regex, cfg, pda, tm");
}

TEST_F(Gui, EveryExampleRuns)
{
    auto * tabs = window.findChild< QTabWidget * >("modes");
    for (int t = 0; t < tabs->count(); ++t)
    {
        tabs->setCurrentIndex(t);
        DocumentTab * tab = window.currentTab();
        for (int i = 0; i < tab->exampleTitles().size(); ++i)
        {
            tab->loadExample(i);
            EXPECT_FALSE(tab->isModified());
            EXPECT_EQ(verdict(tab->runBar()->input()), "Accepted")
                << tab->typeName().toStdString() << " example " << i;
            window.grab();                                  // paints every widget
        }
    }
}

TEST_F(Gui, GrammarDerivationGrowsStepByStep)
{
    GrammarTab * g = window.grammarTab();
    show(g);
    g->loadExample(0);
    g->runBar()->setInput("aabb");
    g->runBar()->stepForward();
    EXPECT_EQ(g->treeView()->visibleNodes(), 1);
    g->runBar()->stepForward();
    EXPECT_EQ(g->treeView()->visibleNodes(), 4);
    EXPECT_TRUE(g->derivationText().contains("aSb"));
    EXPECT_FALSE(g->derivationText().contains("aaSbb"));
    g->runBar()->stepForward();
    EXPECT_TRUE(g->derivationText().contains("aaSbb"));
    g->runBar()->toEnd();
    EXPECT_EQ(g->treeView()->visibleNodes(), 8);            // S aSb aSb ε
    EXPECT_EQ(g->runBar()->verdictText().toStdString(), "Accepted");
    EXPECT_EQ(verdict("aab"), "Rejected");
}

// The NFA of "the symbol n from the end is a" gets long sets of states.
TEST_F(Gui, StepsCanBeReadInFull)
{
    MachineTab * tab = window.machineTab(Kind::NFA);
    show(tab);
    tab->loadExample(2);
    for (int i = 0; i < 4; ++i) tab->canvas()->addStateInView(false);
    core::Machine m = tab->machine();
    for (const core::State & s : m.states)                  // from everywhere to everywhere
        for (const core::State & t : m.states)
            if (!m.edge(s.id, t.id)) m.edges.push_back({s.id, t.id, core::parse_rules(m, "a")});
    tab->replaceMachine(m, "aaaaaaaaaaaaaaaaaaaaaaaa", "");
    RunBar * r = tab->runBar();
    r->stepForward();
    r->stepForward();

    // the text in the table is wider than its column
    QTableWidget * table = tab->stepTable()->table();
    const QString state = table->item(1, 1)->text();
    EXPECT_EQ(state.toStdString(), "{q0, q1, q2, q3, q4, q5, q6, q7}");
    EXPECT_GT(table->fontMetrics().horizontalAdvance(state), table->columnWidth(1));
    EXPECT_TRUE(table->item(1, 1)->toolTip().contains(state));
    // the box below it has all of it, for the current step ...
    EXPECT_TRUE(tab->stepTable()->detail().contains("State: " + state)) << tab->stepTable()->detail().toStdString();
    EXPECT_TRUE(tab->stepTable()->detail().startsWith("Step: 1\n"));
    // ... and for a row that is clicked
    QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualItemRect(table->item(3, 1)).center());
    EXPECT_EQ(r->index(), 3);
    EXPECT_TRUE(tab->stepTable()->detail().startsWith("Step: 3\n"));
    EXPECT_TRUE(tab->stepTable()->detail().contains("Unread: " + QString(21, 'a')));
    r->reset();
    EXPECT_EQ(tab->stepTable()->detail().toStdString(), "");

    // the other tabs with steps work the same way
    show(window.grammarTab());
    window.grammarTab()->loadExample(2);
    window.grammarTab()->runBar()->toEnd();
    auto * slr = window.grammarTab()->findChild< StepTable * >();
    emit slr->table()->cellClicked(4, 0);
    EXPECT_EQ(slr->detail().toStdString(), "Stack: 0 T 3 * 7\nUnread: ( id + id ) $\nAction: shift 4");
    show(window.regexTab());
    window.regexTab()->loadExample(0);
    window.regexTab()->runBar()->toEnd();
    EXPECT_TRUE(window.regexTab()->findChild< StepTable * >()->detail().contains("What may still follow: "));
}

TEST_F(Gui, TheCurrentStepStaysInView)
{
    MachineTab * tab = window.machineTab(Kind::PDA);
    show(tab);
    tab->loadExample(1);
    tab->runBar()->toEnd();
    QTableWidget * table = tab->stepTable()->table();
    const int last = table->rowCount() - 1;
    ASSERT_GE(last, 6);
    auto in_view = [&]
    {
        QTest::qWait(20);
        return table->viewport()->rect().contains(table->visualItemRect(table->item(last, 0)));
    };
    EXPECT_TRUE(in_view());
    tab->stepTable()->setSizes({100, 400});                 // smaller table, larger text below it
    EXPECT_TRUE(in_view());

    // the header of the last column fits when another column is the wide one
    show(window.regexTab());
    QHeaderView * header = window.regexTab()->findChild< StepTable * >()->table()->horizontalHeader();
    EXPECT_GE(header->sectionSize(3), header->sectionSizeHint(3));
}

TEST_F(Gui, NfaStepsCanBeSplitIntoMoves)
{
    MachineTab * tab = window.machineTab(Kind::NFA);
    show(tab);
    tab->loadExample(0);                                    // input 1001
    auto * box = tab->findChild< QCheckBox * >();
    RunBar * r = tab->runBar();
    r->toEnd();
    EXPECT_EQ(r->count(), 5);
    QTest::mouseClick(box, Qt::LeftButton, {}, QPoint(8, box->height() / 2));
    ASSERT_TRUE(box->isChecked());
    EXPECT_EQ(r->count(), 9);                               // computed again
    EXPECT_EQ(r->index(), 0);
    r->goTo(4);
    EXPECT_EQ(tab->stepTable()->table()->item(4, 1)->text().toStdString(), "{q0}, waiting: {q0, q1}");
    window.grab();
    r->toEnd();
    EXPECT_EQ(r->verdictText().toStdString(), "Accepted");
    box->setChecked(false);
    EXPECT_EQ(r->count(), 5);
}

TEST_F(Gui, PdaShowsAllGuesses)
{
    MachineTab * tab = window.machineTab(Kind::PDA);
    show(tab);
    tab->loadExample(1);                                    // palindromes, input 0110
    RunBar * r = tab->runBar();
    auto * stack = tab->findChild< StackWidget * >();
    auto * branches = tab->findChild< BranchWidget * >();
    EXPECT_TRUE(stack->isVisible());
    EXPECT_FALSE(branches->isVisible());
    tab->findChild< QCheckBox * >()->setChecked(true);
    EXPECT_FALSE(stack->isVisible());
    EXPECT_TRUE(branches->isVisible());

    r->toEnd();
    EXPECT_EQ(r->verdictText().toStdString(), "Accepted");
    EXPECT_EQ(branches->count(), 1);
    r->goTo(4);
    EXPECT_EQ(branches->count(), 3);
    window.grab();
    // one row per branch, all rows of the step are selected
    QTableWidget * table = tab->stepTable()->table();
    EXPECT_EQ(table->selectionModel()->selectedRows().size(), 3);
    const QString detail = tab->stepTable()->detail();
    EXPECT_EQ(detail.count("State: "), 3) << detail.toStdString();
    EXPECT_TRUE(detail.contains("State: pop (stuck),  Unread: 0,  Stack: 110Z")) << detail.toStdString();
    // a click on the second row of step 2
    int row = 0;
    while (table->item(row, 0)->text() != "2") ++row;
    emit table->cellClicked(row + 1, 0);
    EXPECT_EQ(r->index(), 2);
    EXPECT_EQ(table->selectionModel()->selectedRows().size(), 3);
    EXPECT_EQ(tab->stepTable()->detail().count("State: "), 1);

    EXPECT_EQ(verdict("011"), "Rejected");
    for (int i = 0; i < tab->exampleTitles().size(); ++i)
    {
        tab->loadExample(i);
        EXPECT_EQ(verdict(r->input()), "Accepted");
        window.grab();
    }
    tab->canvas()->addStateInView(false);                   // an edit forgets the run
    EXPECT_EQ(branches->count(), 0);
}

TEST_F(Gui, PdaSaysWhetherItIsDeterministic)
{
    MachineTab * tab = window.machineTab(Kind::PDA);
    show(tab);
    auto * type_label = tab->findChild< QLabel * >("determinism");
    tab->loadExample(0);
    EXPECT_EQ(type_label->text().toStdString(), "Deterministic");
    tab->loadExample(1);
    EXPECT_EQ(type_label->text().toStdString(), "Nondeterministic");

    Canvas * c = blank(Kind::PDA);
    c->addStateInView(false);
    auto self_loop = [&](const QString & text)
    {
        core::Machine m = c->machine();
        const int q = m.states.at(0).id;
        m.edges = {{q, q, core::parse_rules(m, text.toStdString())}};
        tab->replaceMachine(m, "", "");
    };
    self_loop("a, Z -> Z; b, Z -> Z");
    EXPECT_EQ(type_label->text().toStdString(), "Deterministic");
    self_loop("a, Z -> Z; ~, Z -> Z");
    EXPECT_EQ(type_label->text().toStdString(), "Nondeterministic");
    tab->undo();
    EXPECT_EQ(type_label->text().toStdString(), "Deterministic");
}

//-----------------------------------------------------------------------------
// Conversions between tabs
//-----------------------------------------------------------------------------
TEST_F(Gui, TheEmptySetOfStatesIsCalledNull)
{
    show(window.machineTab(Kind::NFA));
    window.machineTab(Kind::NFA)->loadExample(1);
    press("To DFA");
    ASSERT_EQ(window.currentTab(), window.machineTab(Kind::DFA));
    EXPECT_TRUE(canvas(Kind::DFA)->machine().state_named("Null"));
    EXPECT_FALSE(canvas(Kind::DFA)->machine().state_named("∅"));
}

TEST_F(Gui, ConversionChainKeepsTheLanguage)
{
    show(window.regexTab());
    window.regexTab()->setRegex("(a|b)*abb", "babb");
    auto check = [&](DocumentTab * expected)
    {
        ASSERT_EQ(window.currentTab(), expected);
        EXPECT_EQ(expected->runBar()->input().toStdString(), "babb");
        EXPECT_EQ(verdict("ab"), "Rejected");
        EXPECT_EQ(verdict("babb"), "Accepted");
    };
    check(window.regexTab());
    press("To NFA");
    check(window.machineTab(Kind::NFA));
    press("To DFA");
    check(window.machineTab(Kind::DFA));
    press("Minimize");
    check(window.machineTab(Kind::DFA));
    EXPECT_EQ(window.machineTab(Kind::DFA)->machine().states.size(), 4u);
    press("To regex");
    check(window.regexTab());
    press("To minimal DFA");
    check(window.machineTab(Kind::DFA));
    EXPECT_EQ(window.machineTab(Kind::DFA)->machine().states.size(), 4u);
    press("Complement");
    EXPECT_EQ(verdict("babb"), "Rejected");
    window.currentTab()->undo();                            // conversions can be undone
    EXPECT_EQ(verdict("babb"), "Accepted");
    press("To NFA");
    check(window.machineTab(Kind::NFA));
}

TEST_F(Gui, GrammarToPda)
{
    show(window.grammarTab());
    window.grammarTab()->loadExample(1);
    press("To PDA");
    ASSERT_EQ(window.currentTab(), window.machineTab(Kind::PDA));
    EXPECT_EQ(verdict("(())()"), "Accepted");
    EXPECT_EQ(verdict("(()"), "Rejected");
}

//-----------------------------------------------------------------------------
// Files
//-----------------------------------------------------------------------------
TEST_F(Gui, SaveAndOpenEveryKind)
{
    QTemporaryDir dir;
    QString error;
    auto * tabs = window.findChild< QTabWidget * >("modes");
    for (int t = 0; t < tabs->count(); ++t)
    {
        tabs->setCurrentIndex(t);
        DocumentTab * tab = window.currentTab();
        tab->loadExample(1);
        const QJsonObject before = tab->save();
        const QString path = dir.filePath(tab->typeName() + ".automaton");
        ASSERT_TRUE(window.writeFile(tab, path, &error)) << error.toStdString();
        tab->newDocument();
        EXPECT_NE(tab->save(), before);
        tabs->setCurrentIndex((t + 1) % tabs->count());
        ASSERT_TRUE(window.readFile(path, &error)) << error.toStdString();
        EXPECT_EQ(window.currentTab(), tab);
        EXPECT_EQ(tab->save(), before);
        EXPECT_FALSE(tab->isModified());
        EXPECT_EQ(verdict(tab->runBar()->input()), "Accepted");
    }
}

// Saving after a conversion must not overwrite the file that was open in the
// tab the result went to.
TEST_F(Gui, ConversionDetachesTheTargetFromItsFile)
{
    QTemporaryDir dir;
    QString error;
    MachineTab * dfa = window.machineTab(Kind::DFA);
    ASSERT_TRUE(window.writeFile(dfa, dir.filePath("mine.automaton"), &error));
    ASSERT_TRUE(window.writeFile(window.regexTab(), dir.filePath("re.automaton"), &error));
    show(dfa);
    press("Minimize");                                      // an edit of the same machine
    EXPECT_FALSE(dfa->path.isEmpty());
    press("To regex");
    EXPECT_TRUE(window.regexTab()->path.isEmpty());
    press("To minimal DFA");
    EXPECT_TRUE(dfa->path.isEmpty());
}

TEST_F(Gui, FilesFromBeforeTheRenameStillOpen)
{
    QTemporaryDir dir;
    const QString path = dir.filePath("old.automaton");
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write("{\"format\":\"automata-app\",\"version\":1,\"type\":\"dfa\",\"states\":"
            "[{\"id\":0,\"name\":\"old\"}],\"edges\":[],\"start\":0}");
    f.close();
    QString error;
    ASSERT_TRUE(window.readFile(path, &error)) << error.toStdString();
    EXPECT_EQ(canvas(Kind::DFA)->machine().states.at(0).name, "old");
    EXPECT_EQ(window.windowTitle(), "old.automaton - Automata Maker");

    // Saving writes the new name.
    ASSERT_TRUE(window.writeFile(window.machineTab(Kind::DFA), path, &error)) << error.toStdString();
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_TRUE(f.readAll().contains("\"automata-maker\""));
}

TEST_F(Gui, FilesAreSavedInTheDefaultFolder)
{
    // unless the user chooses another one
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    EXPECT_EQ(MainWindow::defaultFolder(), QDir(documents).filePath("Automata Maker"));
    MainWindow::setDefaultFolder("/this/folder/does/not/exist");
    EXPECT_EQ(MainWindow::defaultFolder(), QDir(documents).filePath("Automata Maker"));

    QTemporaryDir dir;
    ASSERT_TRUE(QDir(dir.path()).mkdir("mine") && QDir(dir.path()).mkdir("other"));
    MainWindow::setDefaultFolder(dir.path());
    menu("&Default folder...", [&](QDialog * d)
    {
        auto * f = qobject_cast< QFileDialog * >(d);
        ASSERT_TRUE(f);
        EXPECT_EQ(f->directory(), QDir(dir.path()));
        f->setDirectory(dir.filePath("mine"));
        static_cast< QDialog * >(f)->accept();
    });
    EXPECT_EQ(QDir(MainWindow::defaultFolder()), QDir(dir.filePath("mine")));

    show(window.machineTab(Kind::TM));
    menu("&Save", [&](QDialog * d)
    {
        EXPECT_EQ(static_cast< QFileDialog * >(d)->directory(), QDir(dir.filePath("mine")));
        static_cast< QDialog * >(d)->accept();
    });
    EXPECT_TRUE(QFile::exists(dir.filePath("mine/tm.automaton")));
    // saving under another name starts where the file is
    QString error;
    ASSERT_TRUE(window.writeFile(window.currentTab(), dir.filePath("other/x.automaton"), &error));
    menu("Save &as...", [&](QDialog * d)
    {
        EXPECT_EQ(static_cast< QFileDialog * >(d)->directory(), QDir(dir.filePath("other")));
        d->reject();
    });
    menu("&Open...", [&](QDialog * d)
    {
        EXPECT_EQ(static_cast< QFileDialog * >(d)->directory(), QDir(dir.filePath("mine")));
        d->reject();
    });
    QSettings().clear();
}

TEST_F(Gui, DamagedFilesAreRejected)
{
    QTemporaryDir dir;
    const QJsonObject before = window.machineTab(Kind::DFA)->save();
    const char * const files[] = {
        "", "not json", "{}", "{\"format\":\"automata-maker\",\"version\":1,\"type\":\"dfa\"}",
        "{\"format\":\"automata-maker\",\"version\":99,\"type\":\"dfa\"}",
        "{\"format\":\"automata-maker\",\"version\":1,\"type\":\"dfa\",\"states\":[{\"id\":0}],\"edges\":[]}",
        ("{\"format\":\"automata-maker\",\"version\":1,\"type\":\"dfa\",\"states\":[{\"id\":0,\"name\":\"q\"}],"
         "\"edges\":[{\"from\":0,\"to\":7,\"moves\":[{\"read\":\"a\"}]}]}")};
    for (const char * text : files)
    {
        const QString path = dir.filePath("x.automaton");
        QFile f(path);
        ASSERT_TRUE(f.open(QIODevice::WriteOnly));
        f.write(text);
        f.close();
        QString error;
        EXPECT_FALSE(window.readFile(path, &error)) << text;
        EXPECT_FALSE(error.isEmpty());
    }
    EXPECT_EQ(window.machineTab(Kind::DFA)->save(), before);    // left alone
}

TEST_F(Gui, AboutShowsTheVersion)
{
    QString text;
    menu("&About Automata Maker", [&](QDialog * d)
    {
        text = static_cast< QMessageBox * >(d)->text();
        d->close();
    });
    EXPECT_TRUE(text.contains(QStringLiteral("Automata Maker " APP_VERSION))) << text.toStdString();
}

TEST_F(Gui, HelpExplainsTheSymbols)
{
    show(window.regexTab());
    EXPECT_FALSE(window.findChild< SymbolHelp * >());
    for (QAction * m : window.menuBar()->actions())
        for (QAction * action : m->menu()->actions())
            if (action->shortcut() == QKeySequence(Qt::Key_F1)) action->trigger();
    auto * help = window.findChild< SymbolHelp * >();
    ASSERT_TRUE(help);
    EXPECT_TRUE(help->isVisible());
    const QString text = help->text();
    for (const char * s : {"DFA and NFA", "PDA", "Turing machine", "Regular expressions", "Grammars", "~", "ε", "->", "Null",
                           "Sigma", "delta", "Gamma", "a, X -> Y X", "0 -> X, R", "a|b", "<if>", "s5"})
        EXPECT_TRUE(text.contains(s)) << s;

    // it opens at the section of the current tab
    auto * browser = help->findChild< QTextBrowser * >();
    QCoreApplication::processEvents();
    const int at_regex = browser->verticalScrollBar()->value();
    EXPECT_GT(at_regex, 0);
    help->close();
    show(window.machineTab(Kind::DFA));
    QTest::mouseClick(window.findChild< QToolButton * >("symbols"), Qt::LeftButton);
    EXPECT_TRUE(help->isVisible());
    QCoreApplication::processEvents();
    EXPECT_LT(browser->verticalScrollBar()->value(), at_regex);
}

TEST_F(Gui, TheEmptyStringIsNotASymbol)
{
    MachineTab * tab = window.machineTab(Kind::PDA);
    blank(Kind::PDA);
    canvas(Kind::PDA)->addStateInView(true);
    QList< QLineEdit * > fields;
    for (QLineEdit * e : tab->findChildren< QLineEdit * >())
        if (e->objectName() != "input" && e->isVisible()) fields << e;
    ASSERT_EQ(fields.size(), 2);                            // extra symbols, start of the stack
    for (QLineEdit * e : fields)
    {
        e->setFocus();
        e->selectAll();
        QTest::keyClicks(e, e == fields[0] ? "a ~ b eps" : "~");
        QTest::keyClick(e, Qt::Key_Return);
    }
    EXPECT_EQ(core::join(tab->machine().alphabet, " "), "a b");
    EXPECT_EQ(tab->machine().bottom, "Z");
    EXPECT_EQ(verdict("~"), "Accepted");
    EXPECT_EQ(tab->runBar()->count(), 1);
}

int main(int argc, char * argv[])
{
    ::testing::InitGoogleTest(&argc, argv);
#ifndef Q_OS_WIN
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
#endif
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);    // tests can only use Qt's own
    QApplication app(argc, argv);
    // keep away from the settings of the real app
    QTemporaryDir settings;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
    app.setOrganizationName("Automata Maker");
    app.setApplicationName("Tests");
    theme::apply(app);
    return RUN_ALL_TESTS();
}
