#include "mainwindow.h"
#include "canvas.h"
#include "grammartab.h"
#include "help.h"
#include "machinetab.h"
#include "regextab.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMenuBar>
#include <QMessageBox>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>

using core::Kind;

namespace
{
    const char * const FORMAT = "automata-maker";
    const char * const OLD_FORMAT = "automata-app";     // the app's first name
    const char * const FILTER = "Automata (*.automaton);;All files (*)";
    const char * const FOLDER = "folder";               // key in the settings
}

MainWindow::MainWindow()
{
    tabs_ = new QTabWidget;
    tabs_->setObjectName("modes");
    tabs_->setDocumentMode(true);
    setCentralWidget(tabs_);

    for (Kind kind : {Kind::DFA, Kind::NFA, Kind::PDA, Kind::TM}) machines_ << new MachineTab(kind);
    // regular languages, then context-free ones, then the rest
    addTab(machineTab(Kind::DFA), tr("DFA"));
    addTab(machineTab(Kind::NFA), tr("NFA"));
    addTab(regex_ = new RegexTab, tr("Regex"));
    addTab(grammar_ = new GrammarTab, tr("Grammar (CFG)"));
    addTab(machineTab(Kind::PDA), tr("PDA"));
    addTab(machineTab(Kind::TM), tr("Turing machine"));

    // Not a corner widget of the tabs: the style draws a line next to those.
    symbols_button_ = new QToolButton(tabs_);
    symbols_button_->setObjectName("symbols");
    symbols_button_->setText(tr("Symbols"));
    symbols_button_->setToolTip(tr("What ε, → and the other symbols mean (F1)"));
    connect(symbols_button_, &QToolButton::clicked, this, &MainWindow::showSymbols);

    buildMenus();
    connect(tabs_, &QTabWidget::currentChanged, this, &MainWindow::updateTitle);
    updateTitle();
    resize(1280, 820);
}

MainWindow::~MainWindow()
{
    // Tabs still emit modifiedChanged() while they are being destroyed (the
    // undo stacks do), when updateTitle() can no longer look at them.
    for (int i = 0; i < tabs_->count(); ++i) tabs_->widget(i)->disconnect(this);
}

void MainWindow::resizeEvent(QResizeEvent * e)
{
    QMainWindow::resizeEvent(e);
    symbols_button_->adjustSize();
    symbols_button_->move(width() - symbols_button_->width() - 12, 5);
}

void MainWindow::addTab(DocumentTab * tab, const QString & title)
{
    tabs_->addTab(tab, title);
    titles_ << title;
    connect(tab, &DocumentTab::modifiedChanged, this, &MainWindow::updateTitle);
    connect(tab, &DocumentTab::machineProduced, this,
            [this](const core::Machine & m, const QString & input, const QString & report)
    {
        MachineTab * target = machineTab(m.kind);
        tabs_->setCurrentWidget(target);
        target->path.clear();                   // never save over the old file
        target->replaceMachine(m, input, report);
        updateTitle();
    });
    connect(tab, &DocumentTab::regexProduced, this,
            [this](const QString & regex, const QString & input, const QString & description)
    {
        tabs_->setCurrentWidget(regex_);
        regex_->path.clear();
        regex_->setRegex(regex, input, description);
        updateTitle();
    });
    connect(tab, &DocumentTab::grammarProduced, this,
            [this](const QString & grammar, const QString & input, const QString & description, const QString & report)
    {
        tabs_->setCurrentWidget(grammar_);
        grammar_->path.clear();
        grammar_->setGrammar(grammar, input, description, report);
        updateTitle();
    });
}

MachineTab * MainWindow::machineTab(Kind kind) const { return machines_[int(kind)]; }

DocumentTab * MainWindow::currentTab() const { return static_cast< DocumentTab * >(tabs_->currentWidget()); }

void MainWindow::updateTitle()
{
    for (int i = 0; i < tabs_->count(); ++i)
    {
        const auto * tab = static_cast< DocumentTab * >(tabs_->widget(i));
        tabs_->setTabText(i, titles_[i] + (tab->isModified() ? " •" : ""));
        tabs_->setTabToolTip(i, tab->path);
    }
    const DocumentTab * tab = currentTab();
    for (QAction * a : {export_, copy_})
        if (a) a->setEnabled(qobject_cast< const MachineTab * >(tab));
    setWindowTitle((tab->path.isEmpty() ? QString() : QFileInfo(tab->path).fileName() + " - ") + tr("Automata Maker"));
}

void MainWindow::buildMenus()
{
    QMenu * file = menuBar()->addMenu(tr("&File"));
    file->addAction(tr("&New"), QKeySequence::New, this, &MainWindow::newDocument);
    file->addAction(tr("&Open..."), QKeySequence::Open, this, &MainWindow::open);
    file->addSeparator();
    file->addAction(tr("&Save"), QKeySequence::Save, this, [this] { save(currentTab(), false); });
    file->addAction(tr("Save &as..."), QKeySequence::SaveAs, this, [this] { save(currentTab(), true); });
    export_ = file->addAction(tr("&Export to LaTeX..."), this, &MainWindow::exportLatex);
    file->addAction(tr("&Default folder..."), this, &MainWindow::chooseFolder);
    file->addSeparator();
    file->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);

    QMenu * edit = menuBar()->addMenu(tr("&Edit"));
    edit->addAction(tr("&Undo"), QKeySequence::Undo, this, [this] { currentTab()->undo(); });
    edit->addAction(tr("&Redo"), QKeySequence::Redo, this, [this] { currentTab()->redo(); });
    edit->addSeparator();
    copy_ = edit->addAction(tr("&Copy the drawing as LaTeX"), this, [this]
    {
        if (auto * tab = qobject_cast< MachineTab * >(currentTab()))
            QApplication::clipboard()->setText(tab->latex(false));
    });

    QMenu * run = menuBar()->addMenu(tr("&Run"));
    auto action = [&](const QString & text, const QKeySequence & key, void (RunBar::*slot)())
    { run->addAction(text, key, this, [=] { (currentTab()->runBar()->*slot)(); }); };
    action(tr("&Run"), QKeySequence("F5"), &RunBar::run);
    action(tr("Step &forward"), QKeySequence("F10"), &RunBar::stepForward);
    action(tr("Step &back"), QKeySequence("F9"), &RunBar::stepBack);
    action(tr("Skip to the &result"), QKeySequence("F6"), &RunBar::toEnd);

    QMenu * examples = menuBar()->addMenu(tr("E&xamples"));
    for (int t = 0; t < tabs_->count(); ++t)
    {
        auto * tab = static_cast< DocumentTab * >(tabs_->widget(t));
        QMenu * menu = examples->addMenu(titles_[t]);
        const QStringList titles = tab->exampleTitles();
        for (int i = 0; i < titles.size(); ++i)
            menu->addAction(QString(titles[i]).replace("&", "&&"), this, [=]
            {
                tabs_->setCurrentWidget(tab);
                if (!mayDiscard(tab)) return;
                tab->path.clear();
                tab->loadExample(i);
                updateTitle();
            });
    }

    QMenu * help = menuBar()->addMenu(tr("&Help"));
    help->addAction(tr("&Symbols"), QKeySequence(Qt::Key_F1), this, &MainWindow::showSymbols);
    help->addAction(tr("&How to draw a machine"), this, [this]
    {
        QMessageBox::information(this, tr("How to draw a machine"), tr(
            "<p><b>Add a state:</b> drag one from the toolbar, or double-click the canvas.</p>"
            "<p><b>Connect states:</b> drag from the edge of one state to another. Drag out and back "
            "in for a self-loop. Drop on empty canvas to create the next state.</p>"
            "<p><b>Move:</b> drag the middle of a state.</p>"
            "<p><b>Rename or edit:</b> double-click a state or a label.</p>"
            "<p><b>Start and accepting states, delete:</b> right-click.</p>"
            "<p><b>Look around:</b> the wheel scrolls, Ctrl+wheel zooms, the middle button pans.</p>"
            "<p><b>Run:</b> type an input and press Enter. F10 and F9 step forward and back.</p>"));
    });
    help->addSeparator();
    help->addAction(tr("&About Automata Maker"), this, [this]
    {
        QMessageBox::about(this, tr("About Automata Maker"), tr(
            "<h3>Automata Maker %1</h3><p>Draw, run and convert automata.</p>").arg(APP_VERSION));
    });
    help->addAction(tr("About &Qt"), qApp, &QApplication::aboutQt);
}

//-----------------------------------------------------------------------------
// Files
//-----------------------------------------------------------------------------
bool MainWindow::writeFile(DocumentTab * tab, const QString & path, QString * error)
{
    QJsonObject o = tab->save();
    o["format"] = FORMAT;
    if (!o.contains("version")) o["version"] = 1;
    o["type"] = tab->typeName();
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(o).toJson()) < 0 || !f.commit())
    {
        *error = f.errorString();
        return false;
    }
    tab->path = path;
    tab->setSaved();
    updateTitle();
    return true;
}

bool MainWindow::readFile(const QString & path, QString * error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { *error = f.errorString(); return false; }
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    const QString format = o["format"].toString();
    if (format != FORMAT && format != OLD_FORMAT) { *error = tr("This is not an automaton file."); return false; }
    if (o["version"].toInt() > 3) { *error = tr("This file was made by a newer version."); return false; }
    for (int i = 0; i < tabs_->count(); ++i)
    {
        auto * tab = static_cast< DocumentTab * >(tabs_->widget(i));
        if (tab->typeName() != o["type"].toString()) continue;
        tabs_->setCurrentWidget(tab);
        if (!mayDiscard(tab)) return true;      // the user changed their mind
        try { tab->load(o); }
        catch (const std::exception & e) { *error = QString::fromUtf8(e.what()); return false; }
        tab->path = path;
        updateTitle();
        return true;
    }
    *error = tr("Unknown type of automaton: %1").arg(o["type"].toString());
    return false;
}

void MainWindow::openPath(const QString & path)
{
    QString error;
    if (!readFile(path, &error))
        QMessageBox::warning(this, tr("Cannot open file"), path + "\n\n" + error);
}

QString MainWindow::defaultFolder()
{
    const QString chosen = QSettings().value(FOLDER).toString();
    if (!chosen.isEmpty() && QDir(chosen).exists()) return chosen;
    return folderIn(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
}

QString MainWindow::folderIn(const QString & documents)
{
    // No space, which is awkward in a terminal.  Version 0.2.0 had one: go on
    // using its folder until the user renames it, so that no file seems lost.
    const QString name = "AutomataMaker", old = "Automata Maker";
    const QDir d(documents);
    return d.filePath(d.exists(old) && !d.exists(name) ? old : name);
}

void MainWindow::setDefaultFolder(const QString & folder) { QSettings().setValue(FOLDER, folder); }

void MainWindow::chooseFolder()
{
    QDir().mkpath(defaultFolder());
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Default folder for automata"), defaultFolder());
    if (!folder.isEmpty()) setDefaultFolder(folder);
}

void MainWindow::showSymbols()
{
    if (!symbols_) symbols_ = new SymbolHelp(this);
    symbols_->showSection(currentTab()->typeName());
}

void MainWindow::open()
{
    QString from = defaultFolder();
    if (!QDir(from).exists()) from = QFileInfo(from).path();
    const QString path = QFileDialog::getOpenFileName(this, tr("Open"), from, FILTER);
    if (!path.isEmpty()) openPath(path);
}

// Where to save, or nothing if the user cancels.
QString MainWindow::askName(const QString & title, const QString & proposal, const QString & filter,
                            const QString & suffix)
{
    QString path = QFileDialog::getSaveFileName(this, title, proposal, filter);
    if (path.isEmpty() || !QFileInfo(path).suffix().isEmpty()) return path;
    path += suffix;                             // the dialog has not checked this name
    if (QFile::exists(path)
        && QMessageBox::question(this, title, tr("%1 already exists. Replace it?").arg(QFileInfo(path).fileName()))
               != QMessageBox::Yes) return QString();
    return path;
}

bool MainWindow::save(DocumentTab * tab, bool ask_name)
{
    QString path = tab->path;
    if (path.isEmpty() || ask_name)
    {
        if (path.isEmpty())
        {
            QDir().mkpath(defaultFolder());         // the dialog cannot start in a folder that is not there
            path = QDir(defaultFolder()).filePath(tab->typeName() + ".automaton");
        }
        path = askName(tr("Save"), path, FILTER, ".automaton");
        if (path.isEmpty()) return false;
    }
    QString error;
    if (writeFile(tab, path, &error)) return true;
    QMessageBox::warning(this, tr("Cannot save file"), path + "\n\n" + error);
    return false;
}

void MainWindow::exportLatex()
{
    auto * tab = qobject_cast< MachineTab * >(currentTab());
    if (!tab) return;
    QDir().mkpath(defaultFolder());
    const QFileInfo file(tab->path.isEmpty() ? QDir(defaultFolder()).filePath(tab->typeName()) : tab->path);
    const QString path = askName(tr("Export to LaTeX"), file.dir().filePath(file.completeBaseName() + ".tex"),
                                 tr("LaTeX document (*.tex);;All files (*)"), ".tex");
    if (path.isEmpty()) return;
    const QByteArray text = tab->latex(true).toUtf8();
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size() || !f.commit())
        QMessageBox::warning(this, tr("Cannot save file"), path + "\n\n" + f.errorString());
}

void MainWindow::newDocument()
{
    DocumentTab * tab = currentTab();
    if (!mayDiscard(tab)) return;
    tab->path.clear();
    tab->newDocument();
    updateTitle();
}

bool MainWindow::mayDiscard(DocumentTab * tab)
{
    if (!tab->isModified()) return true;
    tabs_->setCurrentWidget(tab);
    const auto answer = QMessageBox::question(
        this, tr("Unsaved changes"), tr("Save the changes to this %1 first?").arg(titles_[tabs_->indexOf(tab)]),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (answer == QMessageBox::Save) return save(tab, false);
    return answer == QMessageBox::Discard;
}

void MainWindow::closeEvent(QCloseEvent * e)
{
    for (int i = 0; i < tabs_->count(); ++i)
        if (!mayDiscard(static_cast< DocumentTab * >(tabs_->widget(i)))) { e->ignore(); return; }
    e->accept();
}
