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

#include <algorithm>
#include <cstdlib>
#include <functional>

#include <QApplication>
#include <QClipboard>
#include <QCheckBox>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QHelpEvent>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QScrollBar>
#include <QTabBar>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QWheelEvent>

#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#endif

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

    static void wheel(QWidget * w, const QPoint & at, int delta)
    {
        QWheelEvent e(at, w->mapToGlobal(at), {}, {0, delta}, Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
        QApplication::sendEvent(w, &e);
    }

    static void dragIn(QWidget * w, const QPoint & from, const QPoint & to)
    {
        QTest::mousePress(w, Qt::LeftButton, {}, from);
        QMouseEvent move(QEvent::MouseMove, to, w->mapToGlobal(to), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &move);
        QTest::mouseRelease(w, Qt::LeftButton, {}, to);
    }

    // The box on the Description page of the current tab.
    QPlainTextEdit * description() { return window.currentTab()->findChild< QPlainTextEdit * >("description"); }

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

// A click on a branch shows only the way it took; a second click all branches.
TEST_F(Gui, ABranchOfAPdaCanBeFollowed)
{
    MachineTab * tab = window.machineTab(Kind::PDA);
    show(tab);
    tab->loadExample(1);                                    // palindromes, input 0110: push, pop, done
    RunBar * r = tab->runBar();
    Canvas * c = tab->canvas();
    auto * branches = tab->findChild< BranchWidget * >();
    QTableWidget * table = tab->stepTable()->table();
    tab->findChild< QCheckBox * >()->setChecked(true);
    QCoreApplication::processEvents();
    r->toEnd();
    auto has = [&](int state, const QColor & colour)        // above the name
    {
        const QPoint at = c->statePoint(state), up(0, (c->statePoint(state, true).x() - at.x()) * 6 / 10);
        const QColor x = c->viewport()->grab().toImage().pixelColor(at - up);
        return std::max({std::abs(x.red() - colour.red()), std::abs(x.green() - colour.green()),
                         std::abs(x.blue() - colour.blue())}) < 6;
    };
    auto selected = [&]
    {
        QStringList rows;
        for (const QModelIndex & i : table->selectionModel()->selectedRows())
            rows << table->item(i.row(), 0)->text() + " " + table->item(i.row(), 1)->text();
        rows.sort();
        return rows.join(", ").toStdString();
    };
    auto click = [&](int i)
    {
        QWidget * at = branches->childAt(branches->branchPoint(i));
        QTest::mouseClick(at, Qt::LeftButton, {}, at->mapFrom(branches, branches->branchPoint(i)));
    };

    // step 4: several branches, one that only pushed and others that went on to pop
    r->goTo(4);
    ASSERT_EQ(branches->count(), 3);
    EXPECT_EQ(branches->chosen(), -1);
    EXPECT_TRUE(has(0, theme::ACTIVE));
    EXPECT_TRUE(has(1, theme::ACTIVE));
    const std::string everything = selected();
    int pushes = -1;
    for (int i = 0; i < 3; ++i)
    {
        click(i);
        EXPECT_EQ(branches->chosen(), i);
        EXPECT_EQ(r->index(), 4);
        EXPECT_EQ(table->selectionModel()->selectedRows().size(), 5);       // one for each step
        if (selected() == "0 push, 1 push, 2 push, 3 push, 4 push") pushes = i;
    }
    ASSERT_GE(pushes, 0);
    click(pushes);
    EXPECT_TRUE(has(0, theme::ACTIVE));
    EXPECT_TRUE(has(1, theme::PAPER));              // other branches are there, but not this one
    click(pushes);
    EXPECT_EQ(branches->chosen(), -1);
    EXPECT_EQ(selected(), everything);
    EXPECT_TRUE(has(1, theme::ACTIVE));

    // the branch that accepts, from its row in the table
    r->toEnd();
    const int last = table->rowCount() - 1;
    emit table->cellClicked(last, 0);
    EXPECT_EQ(branches->chosen(), 0);
    EXPECT_TRUE(has(0, theme::WAITING));            // been there
    EXPECT_TRUE(has(1, theme::WAITING));
    EXPECT_TRUE(has(2, theme::GOOD_SOFT));
    EXPECT_TRUE(tab->stepTable()->detail().contains("accepts"));
    // stepping back and forth stays on the route
    const int end = r->index();
    for (int i = end - 1; i >= 0; --i)
    {
        r->goTo(i);
        EXPECT_GE(branches->chosen(), 0) << i;
        EXPECT_EQ(table->selectionModel()->selectedRows().size(), i + 1);
    }
    EXPECT_TRUE(has(0, theme::ACTIVE));
    EXPECT_TRUE(has(1, theme::PAPER));
    r->goTo(end);
    EXPECT_TRUE(has(2, theme::GOOD_SOFT));

    // a branch that ends is left again when the others go on
    for (int i = 0; i < table->rowCount(); ++i)
        if (table->item(i, 1)->text().contains("stuck"))
        {
            emit table->cellClicked(i, 0);
            EXPECT_GE(branches->chosen(), 0);
            EXPECT_TRUE(has(1, theme::BAD_SOFT));
            r->goTo(r->index() + 1);
            EXPECT_EQ(branches->chosen(), -1);
            break;
        }
    // and a new run starts without one
    emit table->cellClicked(last, 0);
    EXPECT_EQ(verdict("0110"), "Accepted");
    EXPECT_EQ(branches->chosen(), -1);
}

// The buttons that scroll tabs must show their arrows, and a new page makes
// room for itself.
TEST_F(Gui, AllTabsCanBeReached)
{
    MachineTab * pda = window.machineTab(Kind::PDA);
    show(pda);
    pda->loadExample(0);
    press("To grammar");
    auto * info = window.grammarTab()->findChild< QTabWidget * >();
    QCoreApplication::processEvents();
    EXPECT_GE(info->width(), info->tabBar()->sizeHint().width());

    info->setFixedWidth(200);                               // now they cannot fit
    QCoreApplication::processEvents();
    int arrows = 0;
    for (QToolButton * b : info->tabBar()->findChildren< QToolButton * >())
    {
        if (!b->isVisible() || !b->isEnabled()) continue;
        const QImage image = b->grab().toImage();
        int dark = 0;
        for (int x = 0; x < image.width(); ++x)
            for (int y = 0; y < image.height(); ++y) dark += image.pixelColor(x, y).lightness() < 160;
        EXPECT_GT(dark, 5);
        ++arrows;
    }
    EXPECT_GE(arrows, 1);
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

TEST_F(Gui, PdaToGrammar)
{
    GrammarTab * grammar = window.grammarTab();
    MachineTab * pda = window.machineTab(Kind::PDA);
    auto * text = grammar->findChild< QPlainTextEdit * >("grammar");
    auto * info = grammar->findChild< QTabWidget * >();
    auto page = [&] { return info->tabText(info->currentIndex()); };
    show(grammar);
    grammar->loadExample(3);                                // palindromes, not separated by spaces
    const QString before = text->toPlainText();
    auto * spaced = grammar->findChild< QCheckBox * >();
    EXPECT_FALSE(spaced->isChecked());

    show(pda);
    pda->loadExample(0);                                    // input 000111
    const QString description = pda->save()["description"].toString();
    press("To grammar");
    ASSERT_EQ(window.currentTab(), grammar);
    EXPECT_TRUE(text->toPlainText().startsWith("S -> [q0,Z,*]\n"));
    EXPECT_TRUE(spaced->isChecked());
    EXPECT_TRUE(grammar->isModified());
    EXPECT_EQ(grammar->save()["description"].toString(), description);
    EXPECT_EQ(page(), "Conversion");
    EXPECT_TRUE(grammar->findChild< QPlainTextEdit * >("report")->toPlainText().contains("[p,X,q]"));
    EXPECT_EQ(grammar->runBar()->input(), "000111");
    EXPECT_EQ(verdict("0011"), "Accepted");
    EXPECT_EQ(page(), "Derivation");
    EXPECT_EQ(verdict("0010"), "Rejected");

    // names that are wider than what is below them do not cover their neighbours
    EXPECT_EQ(verdict("0011"), "Accepted");
    const TreeView * tree = grammar->treeView();
    ASSERT_GT(tree->visibleNodes(), 10);
    for (int i = 0; i < tree->visibleNodes(); ++i)
        for (int j = 0; j < i; ++j) EXPECT_FALSE(tree->nodeRect(i).intersects(tree->nodeRect(j))) << i << " and " << j;

    // undo and redo keep the way the symbols are separated
    grammar->undo();
    EXPECT_EQ(text->toPlainText(), before);
    EXPECT_FALSE(spaced->isChecked());
    EXPECT_EQ(verdict("abba"), "Accepted");
    grammar->redo();
    EXPECT_TRUE(spaced->isChecked());
    EXPECT_EQ(verdict("0011"), "Accepted");

    // the page about the conversion goes away with the grammar
    const int conversion = 4;
    EXPECT_EQ(info->tabText(conversion), "Conversion");
    EXPECT_TRUE(info->isTabVisible(conversion));
    grammar->loadExample(0);
    EXPECT_FALSE(info->isTabVisible(conversion));

    // a PDA that cannot be converted stays where it is
    show(pda);
    Canvas * c = blank(Kind::PDA);
    press("To grammar");
    EXPECT_EQ(window.currentTab(), pda);
    drop(c, {200, 200}, "accepting");
    press("To grammar");                                    // accepts only the empty word
    ASSERT_EQ(window.currentTab(), grammar);
    EXPECT_EQ(verdict(""), "Accepted");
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

// The compiler of Visual Studio cannot have raw strings inside the EXPECT macros.
static const QString PHONE = R"(^\(?\d{3}\)?[-.\s]?\d{3}[-.\s]?\d{4}$)";

TEST_F(Gui, RegexesCanBeWrittenInShorthand)
{
    RegexTab * tab = window.regexTab();
    show(tab);
    tab->newDocument();
    auto * text = tab->findChild< QLineEdit * >("regex");
    auto * hint = tab->findChild< QLabel * >("hint");
    auto * shorthand = tab->findChild< QCheckBox * >("shorthand");
    ASSERT_TRUE(text && hint && shorthand);
    EXPECT_FALSE(shorthand->isChecked());
    EXPECT_FALSE(hint->text().contains("Tick Shorthand"));

    // typed without the tick, the app says what to do
    QTest::keyClicks(text, PHONE);
    EXPECT_TRUE(hint->text().contains("Tick Shorthand")) << hint->text().toStdString();
    EXPECT_EQ(verdict("(555) 123-4567"), "Rejected");
    tab->setSaved();
    QTest::mouseClick(shorthand, Qt::LeftButton, {}, QPoint(8, shorthand->height() / 2));
    EXPECT_TRUE(shorthand->isChecked());
    EXPECT_TRUE(tab->isModified());
    EXPECT_FALSE(hint->text().contains("Tick Shorthand"));
    EXPECT_EQ(verdict("(555) 123-4567"), "Accepted");
    EXPECT_EQ(verdict("555-123-456"), "Rejected");
    EXPECT_EQ(verdict("5551234567 "), "Rejected");              // the space counts

    // the machine reads the same input, whether its space is typed or shown
    verdict("(555) 123-4567");
    for (const char * button : {"To NFA", "To minimal DFA"})
    {
        show(tab);
        press(button);
        RunBar * run = window.currentTab()->runBar();
        EXPECT_EQ(run->input(), QString("(555)␣123-4567"));
        EXPECT_EQ(verdict(run->input()), "Accepted") << button;
        EXPECT_EQ(verdict("(555) 123-4567"), "Accepted") << button;
        EXPECT_EQ(verdict("(555)  123-4567"), "Rejected") << button;
    }

    // mistakes are explained in place
    show(tab);
    text->setText("[a-");
    EXPECT_TRUE(hint->text().contains("Pattern")) << hint->text().toStdString();
}

// The regex of a machine is not in shorthand; undo brings both back.
TEST_F(Gui, ConvertingBackLeavesShorthand)
{
    RegexTab * tab = window.regexTab();
    auto * shorthand = tab->findChild< QCheckBox * >("shorthand");
    show(tab);
    tab->loadExample(5);
    const QString before = tab->regex();
    ASSERT_TRUE(shorthand->isChecked());
    press("To minimal DFA");
    press("To regex");
    ASSERT_EQ(window.currentTab(), tab);
    EXPECT_FALSE(shorthand->isChecked());
    const QString after = tab->regex();
    EXPECT_NE(after, before);
    EXPECT_EQ(verdict("23:59"), "Accepted");
    EXPECT_EQ(verdict("24:00"), "Rejected");
    tab->undo();
    EXPECT_EQ(tab->regex(), before);
    EXPECT_TRUE(shorthand->isChecked());
    EXPECT_EQ(verdict("23:59"), "Accepted");
    tab->redo();
    EXPECT_EQ(tab->regex(), after);
    EXPECT_FALSE(shorthand->isChecked());
}

TEST_F(Gui, ShorthandIsSaved)
{
    QTemporaryDir dir;
    QString error;
    const QString path = dir.filePath("phone.automaton");
    RegexTab * tab = window.regexTab();
    show(tab);
    tab->loadExample(4);
    EXPECT_EQ(tab->regex(), PHONE);
    ASSERT_TRUE(window.writeFile(tab, path, &error));
    tab->loadExample(0);
    EXPECT_FALSE(tab->findChild< QCheckBox * >("shorthand")->isChecked());
    EXPECT_FALSE(tab->save().contains("version"));              // older versions can read this one
    ASSERT_TRUE(window.readFile(path, &error)) << error.toStdString();
    EXPECT_TRUE(tab->findChild< QCheckBox * >("shorthand")->isChecked());
    EXPECT_EQ(tab->regex(), PHONE);
    EXPECT_EQ(verdict("555 123 4567"), "Accepted");

    // 0.3 would read \d as d, so it must not open the file
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_EQ(QJsonDocument::fromJson(f.readAll()).object()["version"].toInt(), 3);
}

TEST_F(Gui, ManySymbolsShareALabel)
{
    Canvas * c = blank(Kind::DFA);
    drop(c, {200, 200}, "state");
    drop(c, {420, 200}, "accepting");
    drag(c, c->statePoint(0, true), c->statePoint(1));
    type(c, "0..9, \\s, \\,");
    const std::string all = "0, 1, 2, 3, 4, 5, 6, 7, 8, 9, ␣, ,";
    EXPECT_EQ(label(c, 0, 1), all);
    EXPECT_EQ(verdict("7"), "Accepted");
    EXPECT_EQ(verdict(" "), "Accepted");
    EXPECT_EQ(verdict(","), "Accepted");
    EXPECT_EQ(verdict("77"), "Rejected");

    // the label opens as it was typed, and saving it again changes nothing
    QTest::mouseDClick(c->viewport(), Qt::LeftButton, {}, c->edgePoint(0, 1));
    ASSERT_TRUE(editor(c)->isVisible());
    EXPECT_EQ(editor(c)->toPlainText().toStdString(), "0..9, \\s, \\,");
    QTest::keyClick(editor(c), Qt::Key_Return);
    EXPECT_EQ(label(c, 0, 1), all);
}

// The same shorthand on the arrows of the other machines.
TEST_F(Gui, RangesWorkOnEveryArrow)
{
    struct Case { Kind kind; const char * typed, * opened; std::size_t moves; };
    for (const Case & x : {Case{Kind::NFA, "a..z, ~", "a..z, ~", 27u}, Case{Kind::PDA, "a..z, ~ -> a..z", "a..z, ~ → a..z", 26u},
                           Case{Kind::TM, "a..z -> A..Z, R; 0, 1 -> R", "a..z → A..Z, R\n0, 1 → R", 28u}})
    {
        Canvas * c = blank(x.kind);
        drop(c, {200, 200}, "state");
        drop(c, {420, 200}, "accepting");
        drag(c, c->statePoint(0, true), c->statePoint(1));
        type(c, x.typed);
        ASSERT_TRUE(c->machine().edge(0, 1)) << x.typed;
        const std::vector< core::Rule > rules = c->machine().edge(0, 1)->rules;
        EXPECT_EQ(rules.size(), x.moves) << x.typed;
        EXPECT_EQ(verdict("k"), "Accepted") << x.typed;
        EXPECT_NE(verdict("?"), "Accepted") << x.typed;

        QTest::mouseDClick(c->viewport(), Qt::LeftButton, {}, c->edgePoint(0, 1));
        ASSERT_TRUE(editor(c)->isVisible()) << x.typed;
        EXPECT_EQ(editor(c)->toPlainText().toStdString(), x.opened);
        QTest::keyClick(editor(c), Qt::Key_Return);
        EXPECT_EQ(c->machine().edge(0, 1)->rules, rules) << x.typed;
    }

    // ranges that do not fit together are explained, and nothing is lost
    Canvas * c = canvas(Kind::TM);
    const auto before = c->machine();
    QTest::mouseDClick(c->viewport(), Qt::LeftButton, {}, c->edgePoint(0, 1));
    editor(c)->selectAll();
    type(c, "a..z -> 0..9, R");
    EXPECT_TRUE(editor(c)->isVisible());
    QTest::keyClick(editor(c), Qt::Key_Escape);
    EXPECT_TRUE(c->machine() == before);

    // and the alphabet takes ranges too
    auto * tab = window.machineTab(Kind::DFA);
    show(tab);
    tab->newDocument();
    for (QLineEdit * e : tab->findChildren< QLineEdit * >())
        if (e->toolTip().contains("Extra input symbols"))
        {
            QTest::keyClicks(e, "0..9, x");
            QTest::keyClick(e, Qt::Key_Return);
            EXPECT_EQ(e->text(), QString("0..9, x"));
        }
    EXPECT_EQ(tab->machine().alphabet.size(), 11u);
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

// The blank used to be B.  Machines from then keep it.
TEST_F(Gui, SavedTuringMachinesKeepTheirBlank)
{
    Canvas * c = blank(Kind::TM);
    EXPECT_EQ(c->machine().blank, "#");
    QTemporaryDir dir;
    const QString path = dir.filePath("old.automaton");
    QFile f(path);
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write("{\"format\":\"automata-maker\",\"version\":1,\"type\":\"tm\",\"blank\":\"B\",\"alphabet\":[\"a\"],\"start\":0,"
            "\"states\":[{\"id\":0,\"name\":\"p\"},{\"id\":1,\"name\":\"q\",\"accepting\":true,\"x\":200}],\"edges\":["
            "{\"from\":0,\"to\":0,\"moves\":[{\"read\":\"a\",\"write\":\"a\",\"move\":\"R\"}]},"
            "{\"from\":0,\"to\":1,\"moves\":[{\"read\":\"B\",\"write\":\"B\",\"move\":\"R\"}]}]}");
    f.close();
    QString error;
    ASSERT_TRUE(window.readFile(path, &error)) << error.toStdString();
    c = canvas(Kind::TM);
    EXPECT_EQ(c->machine().blank, "B");
    show(window.machineTab(Kind::TM));
    EXPECT_EQ(verdict("aa"), "Accepted");
    EXPECT_EQ(window.machineTab(Kind::TM)->save()["blank"].toString(), "B");
    window.machineTab(Kind::TM)->newDocument();
    EXPECT_EQ(c->machine().blank, "#");
}

TEST_F(Gui, FilesAreSavedInTheDefaultFolder)
{
    // unless the user chooses another one
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    EXPECT_EQ(MainWindow::defaultFolder(), MainWindow::folderIn(documents));
    MainWindow::setDefaultFolder("/this/folder/does/not/exist");
    EXPECT_EQ(MainWindow::defaultFolder(), MainWindow::folderIn(documents));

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

TEST_F(Gui, TheDefaultFolderHasNoSpace)
{
    QTemporaryDir documents;
    const QDir d(documents.path());
    EXPECT_EQ(MainWindow::folderIn(d.path()), d.filePath("AutomataMaker"));
    // the folder of version 0.2.0 stays in use until it is renamed
    ASSERT_TRUE(d.mkdir("Automata Maker"));
    EXPECT_EQ(MainWindow::folderIn(d.path()), d.filePath("Automata Maker"));
    ASSERT_TRUE(QDir(d).rename("Automata Maker", "AutomataMaker"));
    EXPECT_EQ(MainWindow::folderIn(d.path()), d.filePath("AutomataMaker"));
    // both: the new one
    ASSERT_TRUE(d.mkdir("Automata Maker"));
    EXPECT_EQ(MainWindow::folderIn(d.path()), d.filePath("AutomataMaker"));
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
                           "Sigma", "delta", "Gamma", "eps", "epsilon", "Neutral", "\\d", "[a-z_]", "a{3}", "0..9", "␣", "a..z, a..z -> ~", "a..z -> A..Z, R", "a, X -> YX", "a, X -> Y Z0", "0 -> X, R", "a|b", "<if>", "{}", "∅", "s5", "[p,X,q]", "3 branches"})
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

//-----------------------------------------------------------------------------
// Icon, trees, tape
//-----------------------------------------------------------------------------
TEST_F(Gui, TheAppHasAnIcon)
{
    const QList< QSize > sizes = window.windowIcon().availableSizes();
    EXPECT_TRUE(sizes.contains(QSize(16, 16)));
    EXPECT_TRUE(sizes.contains(QSize(256, 256)));
#ifdef Q_OS_WIN
    // what Explorer shows for the program
    const std::wstring app = QDir::toNativeSeparators(QString::fromUtf8(APP_FILE)).toStdWString();
    EXPECT_EQ(ExtractIconExW(app.c_str(), -1, nullptr, nullptr, 0), 1u);
#endif
}

TEST_F(Gui, TreesCanBeZoomedAndMoved)
{
    show(window.regexTab());
    window.regexTab()->loadExample(2);
    auto * tree = window.regexTab()->findChild< TreeView * >();
    const QRectF whole = tree->treeRect();
    EXPECT_TRUE(QRectF(tree->rect()).contains(whole));

    // the wheel zooms, and what is under the mouse stays there
    const QPoint at = (whole.center() + QPointF(whole.width() / 4, 0)).toPoint();
    auto share = [&] { return (at.x() - tree->treeRect().left()) / tree->treeRect().width(); };
    const qreal before = share();
    wheel(tree, at, 240);
    const QRectF zoomed = tree->treeRect();
    EXPECT_GT(zoomed.width(), whole.width() * 1.3);
    EXPECT_NEAR(share(), before, 0.01);

    dragIn(tree, at, at + QPoint(-60, 25));
    EXPECT_NEAR(tree->treeRect().left(), zoomed.left() - 60, 1);
    EXPECT_NEAR(tree->treeRect().top(), zoomed.top() + 25, 1);
    dragIn(tree, at, at + QPoint(100000, 100000));          // it cannot be lost
    EXPECT_TRUE(tree->treeRect().intersects(tree->rect()));

    QTest::mouseDClick(tree, Qt::LeftButton, {}, at);
    EXPECT_EQ(tree->treeRect(), whole);
    wheel(tree, at, -1200);                                 // never smaller than that
    EXPECT_EQ(tree->treeRect(), whole);
    for (int i = 0; i < 20; ++i) wheel(tree, at, 1200);     // nor endlessly large
    EXPECT_LT(tree->treeRect().width(), whole.width() * 50);

    // the buttons do the same
    QList< QToolButton * > buttons = tree->findChildren< QToolButton * >();
    ASSERT_EQ(buttons.size(), 3);
    QTest::mouseClick(buttons[2], Qt::LeftButton);
    EXPECT_EQ(tree->treeRect(), whole);
    QTest::mouseClick(buttons[1], Qt::LeftButton);
    EXPECT_NEAR(tree->treeRect().width(), whole.width() * 1.25, 1);
    QTest::mouseClick(buttons[0], Qt::LeftButton);
    EXPECT_NEAR(tree->treeRect().width(), whole.width(), 1);

    // stepping keeps the view, another tree starts anew
    show(window.grammarTab());
    window.grammarTab()->loadExample(2);
    EXPECT_EQ(verdict("id + id"), "Accepted");
    auto * parse = window.grammarTab()->findChild< TreeView * >();
    parse->zoom(2, parse->rect().center());
    const QRectF view = parse->treeRect();
    window.currentTab()->runBar()->goTo(2);
    EXPECT_EQ(parse->treeRect(), view);
    EXPECT_EQ(verdict("id * id"), "Accepted");
    EXPECT_TRUE(QRectF(parse->rect()).contains(parse->treeRect()));
}

TEST_F(Gui, TheTapeCanBeScrolled)
{
    MachineTab * tab = window.machineTab(Kind::TM);
    show(tab);
    tab->loadExample(0);
    auto * tape = tab->findChild< TapeWidget * >();
    QScrollBar * bar = tape->scrollBar();
    EXPECT_FALSE(bar->isVisible());
    EXPECT_EQ(verdict("01"), "Accepted");
    EXPECT_FALSE(bar->isVisible());                         // everything is in view

    EXPECT_EQ(verdict(QString(30, '0') + QString(30, '1')), "Accepted");
    ASSERT_TRUE(bar->isVisible());
    EXPECT_EQ(bar->value(), bar->maximum());                // the head is at the right end
    const QImage at_end = tape->grab().toImage();
    wheel(tape, tape->rect().center(), 1200);
    EXPECT_LT(bar->value(), bar->maximum());
    EXPECT_NE(tape->grab().toImage(), at_end);
    bar->setValue(bar->minimum());
    const int first = bar->value();
    dragIn(tape, {600, 30}, {500, 30});
    EXPECT_EQ(bar->value(), first + 100);

    // the next step brings the head back
    tab->runBar()->goTo(tab->runBar()->count() - 2);
    tab->runBar()->toEnd();
    EXPECT_EQ(bar->value(), bar->maximum());
    EXPECT_EQ(tape->grab().toImage(), at_end);

    // the input of the other machines
    show(window.machineTab(Kind::DFA));
    auto * input = window.machineTab(Kind::DFA)->findChild< TapeWidget * >();
    verdict("10010");
    EXPECT_FALSE(input->scrollBar()->isVisible());
    verdict(QString(100, '0'));
    ASSERT_TRUE(input->scrollBar()->isVisible());
    window.currentTab()->runBar()->reset();
    EXPECT_FALSE(input->scrollBar()->isVisible());
}

TEST_F(Gui, HeadsCanStay)
{
    Canvas * c = blank(Kind::TM);
    MachineTab * tab = window.machineTab(Kind::TM);
    drop(c, {200, 200}, "state");
    drop(c, {420, 200}, "accepting");
    drag(c, c->statePoint(0, true), c->statePoint(1));
    type(c, "a -> b, S");
    EXPECT_EQ(label(c, 0, 1), "a → b, N");

    // older versions of the app must not read N as R
    EXPECT_EQ(tab->save()["version"].toInt(), 2);
    QTemporaryDir dir;
    const QString path = dir.filePath("n.automaton");
    QString error;
    ASSERT_TRUE(window.writeFile(tab, path, &error)) << error.toStdString();
    tab->loadExample(0);
    EXPECT_FALSE(tab->save().contains("version"));
    ASSERT_TRUE(window.readFile(path, &error)) << error.toStdString();
    EXPECT_EQ(label(c, 0, 1), "a → b, N");

    EXPECT_EQ(verdict("a"), "Accepted");
    EXPECT_EQ(tab->runBar()->count(), 2);
}

TEST_F(Gui, CykCellsExplainThemselves)
{
    show(window.grammarTab());
    window.grammarTab()->loadExample(0);                    // S -> aSb | ~
    auto hint = [&](int row, int column)
    {
        return window.grammarTab()->findChild< QTableWidget * >("cyk")->item(row, column)->toolTip().toStdString();
    };
    EXPECT_EQ(verdict("aabb"), "Accepted");
    EXPECT_EQ(hint(0, 1), "Part: a  (symbol 2)\nNo variable generates it.");
    EXPECT_NE(hint(1, 1).find("Part: ab  (symbols 2 to 3)\nGenerated by: S"), std::string::npos) << hint(1, 1);
    EXPECT_EQ(hint(1, 0), "Part: aa  (symbols 1 to 2)\nNo variable generates it.");
    EXPECT_NE(hint(3, 0).find("Part: aabb  (the whole input)"), std::string::npos);
    EXPECT_NE(hint(3, 0).find("one of them, so the input is accepted."), std::string::npos) << hint(3, 0);
    EXPECT_EQ(hint(3, 1), "");                              // not part of the table

    // the text comes up anywhere in a cell, and moving on changes it
    auto * table = window.grammarTab()->findChild< QTableWidget * >("cyk");
    EXPECT_EQ(table->toolTip(), "");
    for (auto * t : window.grammarTab()->findChildren< QTabWidget * >())
        for (int i = 0; i < t->count(); ++i)
            if (t->tabText(i) == "CYK table") t->setCurrentIndex(i);
    QCoreApplication::processEvents();
    for (int column : {0, 1})
    {
        const QRect cell = table->visualItemRect(table->item(1, column));
        for (const QPoint & p : {cell.topLeft() + QPoint(1, 1), cell.center(), cell.bottomRight() - QPoint(2, 2)})
        {
            QHelpEvent e(QEvent::ToolTip, p, table->viewport()->mapToGlobal(p));
            QApplication::sendEvent(table->viewport(), &e);
            EXPECT_EQ(QToolTip::text().toStdString(), hint(1, column));
        }
    }
    QToolTip::hideText();

    EXPECT_EQ(verdict("aab"), "Rejected");
    EXPECT_NE(hint(2, 0).find("so the input is rejected."), std::string::npos) << hint(2, 0);
}

//-----------------------------------------------------------------------------
// LaTeX and descriptions
//-----------------------------------------------------------------------------
TEST_F(Gui, DrawingsCanBeExportedToLatex)
{
    show(window.machineTab(Kind::DFA));
    window.machineTab(Kind::DFA)->loadExample(3);
    QTemporaryDir dir;
    MainWindow::setDefaultFolder(dir.path());
    menu("&Export to LaTeX...", [&](QDialog * d)
    {
        EXPECT_EQ(static_cast< QFileDialog * >(d)->directory(), QDir(dir.path()));
        static_cast< QDialog * >(d)->accept();
    });
    QFile f(dir.filePath("dfa.tex"));
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());
    EXPECT_TRUE(text.startsWith("\\documentclass"));
    EXPECT_EQ(text.count("\\node["), 6);
    EXPECT_EQ(text.count(" edge "), 12 - 1);                // F has one arrow with two symbols
    EXPECT_TRUE(text.contains("[loop below] node {$0, 1$}")) << text.toStdString();
    EXPECT_TRUE(text.contains("(D) edge [bend left")) << text.toStdString();
    // an existing file is not replaced without asking, also if the name was typed without .tex
    ASSERT_TRUE(f.isOpen());
    f.close();
    show(window.machineTab(Kind::NFA));
    menu("&Export to LaTeX...", [&](QDialog * d)
    {
        d->findChild< QLineEdit * >("fileNameEdit")->setText("dfa");
        QTimer::singleShot(0, [&]
        {
            auto * question = qobject_cast< QMessageBox * >(QApplication::activeModalWidget());
            ASSERT_TRUE(question);
            EXPECT_TRUE(question->text().contains("dfa.tex"));
            question->button(QMessageBox::No)->click();
        });
        static_cast< QDialog * >(d)->accept();
    });
    ASSERT_TRUE(f.open(QIODevice::ReadOnly));
    EXPECT_EQ(QString::fromUtf8(f.readAll()), text);
    QSettings().clear();
    show(window.machineTab(Kind::DFA));

    // the export does not change the document
    EXPECT_FALSE(window.currentTab()->isModified());
    EXPECT_TRUE(window.currentTab()->path.isEmpty());

    auto copy = [&]
    {
        for (QAction * m : window.menuBar()->actions())
            for (QAction * a : m->menu()->actions())
                if (a->text() == "&Copy the drawing as LaTeX") return a;
        return static_cast< QAction * >(nullptr);
    }();
    ASSERT_TRUE(copy);
    copy->trigger();
    const QString picture = QApplication::clipboard()->text();
    EXPECT_FALSE(picture.contains("documentclass"));
    EXPECT_TRUE(text.contains(picture.mid(picture.indexOf("\\begin"))));

    show(window.regexTab());                                // no drawing here
    EXPECT_FALSE(copy->isEnabled());
    show(window.machineTab(Kind::TM));
    EXPECT_TRUE(copy->isEnabled());
}

TEST_F(Gui, ArrowsKeepTheirShapeInLatex)
{
    Canvas * c = blank(Kind::DFA);
    drop(c, {200, 250}, "state");
    drop(c, {420, 250}, "state");
    drag(c, c->statePoint(0, true), c->statePoint(1));
    type(c, "a");
    EXPECT_EQ(c->arrowShapes()[std::make_pair(0, 1)].bend, 0);
    drag(c, c->statePoint(1, true), c->statePoint(0));
    type(c, "b");
    const auto shapes = c->arrowShapes();
    // both to the left of their way, as in the picture
    EXPECT_GT(shapes.at({0, 1}).bend, 10);
    EXPECT_LT(shapes.at({0, 1}).bend, 45);
    EXPECT_NEAR(shapes.at({0, 1}).bend, shapes.at({1, 0}).bend, 0.1);
    EXPECT_LT(c->edgePoint(0, 1).y(), c->statePoint(0).y());
}

TEST_F(Gui, DescriptionsAreSavedAndUndone)
{
    MachineTab * tab = window.machineTab(Kind::DFA);
    show(tab);
    tab->loadExample(1);
    QPlainTextEdit * box = description();
    ASSERT_TRUE(box);
    EXPECT_TRUE(box->isVisible());                          // examples open with it
    EXPECT_TRUE(box->toPlainText().contains("even number"));
    EXPECT_FALSE(tab->isModified());

    // writing one is a single change, and does not disturb a run
    const QString before = box->toPlainText();
    EXPECT_EQ(verdict("aa"), "Accepted");
    EXPECT_FALSE(box->isVisible());                         // the steps are in front now
    box->selectAll();
    QTest::keyClicks(box, "My first machine");
    EXPECT_TRUE(tab->isModified());
    EXPECT_EQ(tab->machine().description, "My first machine");
    EXPECT_EQ(tab->runBar()->verdictText().toStdString(), "Accepted");
    tab->undo();
    EXPECT_EQ(box->toPlainText(), before);
    EXPECT_FALSE(tab->isModified());
    tab->redo();
    EXPECT_EQ(box->toPlainText(), "My first machine");

    // a change of the drawing in between keeps it
    canvas(Kind::DFA)->addStateInView(false);
    EXPECT_EQ(tab->machine().description, "My first machine");
    tab->undo();
    EXPECT_EQ(box->toPlainText(), "My first machine");
    press("Complement");
    EXPECT_EQ(box->toPlainText(), "The opposite of this machine:\nMy first machine");
    tab->undo();
    EXPECT_EQ(box->toPlainText(), "My first machine");

    // loading the same example again starts from the beginning
    tab->loadExample(1);
    EXPECT_EQ(verdict("aa"), "Accepted");
    tab->loadExample(1);
    EXPECT_TRUE(box->isVisible());
    EXPECT_EQ(tab->runBar()->verdictText().toStdString(), "");
    box->selectAll();
    QTest::keyClicks(box, "My first machine");

    // files, new documents
    QTemporaryDir dir;
    const QString path = dir.filePath("d.automaton");
    QString error;
    ASSERT_TRUE(window.writeFile(tab, path, &error)) << error.toStdString();
    EXPECT_FALSE(tab->isModified());
    tab->newDocument();
    EXPECT_EQ(box->toPlainText(), "");
    EXPECT_FALSE(tab->isModified());
    ASSERT_TRUE(window.readFile(path, &error)) << error.toStdString();
    EXPECT_EQ(box->toPlainText(), "My first machine");
    EXPECT_FALSE(tab->isModified());
}

TEST_F(Gui, DescriptionsOfRegexesAndGrammars)
{
    for (DocumentTab * tab : {static_cast< DocumentTab * >(window.regexTab()),
                              static_cast< DocumentTab * >(window.grammarTab())})
    {
        show(tab);
        tab->loadExample(0);
        QPlainTextEdit * box = description();
        ASSERT_TRUE(box);
        EXPECT_TRUE(box->isVisible());
        EXPECT_GT(box->toPlainText().size(), 20);
        EXPECT_FALSE(tab->isModified());
        tab->runBar()->toEnd();
        EXPECT_FALSE(box->isVisible());
        QTest::keyClicks(box, "Note. ");
        EXPECT_TRUE(tab->isModified());
        EXPECT_TRUE(tab->save()["description"].toString().startsWith("Note. "));
        tab->setSaved();
        EXPECT_FALSE(tab->isModified());
    }

    // conversions take it along
    press("To PDA");
    ASSERT_EQ(window.currentTab(), window.machineTab(Kind::PDA));
    EXPECT_TRUE(description()->toPlainText().startsWith("Note. "));
    show(window.regexTab());
    press("To minimal DFA");
    EXPECT_TRUE(description()->toPlainText().startsWith("Note. "));
    press("To regex");
    ASSERT_EQ(window.currentTab(), window.regexTab());
    EXPECT_TRUE(description()->toPlainText().startsWith("Note. "));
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
