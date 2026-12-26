//=============================================================================
// mainwindow.h -- the tabs, the menus, files, and conversions between tabs
//=============================================================================
#ifndef GUI_MAINWINDOW_H
#define GUI_MAINWINDOW_H

#include "model.h"

#include <QMainWindow>

class DocumentTab;
class GrammarTab;
class MachineTab;
class QTabWidget;
class QToolButton;
class RegexTab;
class SymbolHelp;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow();
    ~MainWindow() override;

    MachineTab * machineTab(core::Kind kind) const;
    RegexTab * regexTab() const { return regex_; }
    GrammarTab * grammarTab() const { return grammar_; }
    DocumentTab * currentTab() const;

    // Both return false (and set error) instead of showing a dialog.
    bool writeFile(DocumentTab * tab, const QString & path, QString * error);
    bool readFile(const QString & path, QString * error);

    void openPath(const QString & path);        // reports errors in a dialog

    // Where the Save and Open dialogs start: the folder the user chose, or
    // else "AutomataMaker" in their documents.
    static QString defaultFolder();
    static QString folderIn(const QString & documents);
    static void setDefaultFolder(const QString & folder);

protected:
    void closeEvent(QCloseEvent * e) override;
    void resizeEvent(QResizeEvent * e) override;

private:
    void buildMenus();
    void addTab(DocumentTab * tab, const QString & title);
    void updateTitle();
    void newDocument();
    void open();
    void exportLatex();
    void chooseFolder();
    void showSymbols();
    QString askName(const QString & title, const QString & proposal, const QString & filter, const QString & suffix);
    bool save(DocumentTab * tab, bool ask_name);
    bool mayDiscard(DocumentTab * tab);         // offers to save changes

    QTabWidget * tabs_;
    QList< MachineTab * > machines_;
    RegexTab * regex_;
    GrammarTab * grammar_;
    QStringList titles_;
    QAction * export_ = nullptr, * copy_ = nullptr;         // only for drawings
    QToolButton * symbols_button_;
    SymbolHelp * symbols_ = nullptr;            // made when it is first opened
};

#endif
