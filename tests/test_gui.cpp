//=============================================================================
// test_gui.cpp -- GoogleTest tests that use the real window the way a user
// does: mouse, keyboard, drops and buttons.
//=============================================================================
#include "canvas.h"
#include "grammartab.h"
#include "machinetab.h"
#include "mainwindow.h"
#include "regextab.h"
#include "storage.h"
#include "theme.h"
#include "treeview.h"

#include <gtest/gtest.h>

#include <QApplication>
#include <QDropEvent>
#include <QFile>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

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

    static std::string label(Canvas * c, int from, int to)
    {
        const core::Edge * e = c->machine().edge(from, to);
        return e ? core::rules_text(c->machine().kind, e->rules) : "(none)";
    }

    void press(const QString & text)
    {
        for (QPushButton * b : window.currentTab()->findChildren< QPushButton * >())
            if (b->text() == text) { QTest::mouseClick(b, Qt::LeftButton); return; }
        FAIL() << "no button " << text.toStdString();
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
    type(c, "", Qt::Key_Return);                            // blank means ε
    EXPECT_EQ(label(c, 0, 1), "ε");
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

//-----------------------------------------------------------------------------
// Conversions between tabs
//-----------------------------------------------------------------------------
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
    QTimer::singleShot(0, [&]
    {
        auto * box = qobject_cast< QMessageBox * >(QApplication::activeModalWidget());
        ASSERT_TRUE(box);
        text = box->text();
        box->close();
    });
    for (QAction * menu : window.menuBar()->actions())
        for (QAction * action : menu->menu()->actions())
            if (action->text() == "&About Automata Maker") action->trigger();
    EXPECT_TRUE(text.contains(QStringLiteral("Automata Maker " APP_VERSION))) << text.toStdString();
}

int main(int argc, char * argv[])
{
    ::testing::InitGoogleTest(&argc, argv);
#ifndef Q_OS_WIN
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
#endif
    QApplication app(argc, argv);
    theme::apply(app);
    return RUN_ALL_TESTS();
}
