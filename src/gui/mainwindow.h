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
class RegexTab;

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

protected:
    void closeEvent(QCloseEvent * e) override;

private:
    void buildMenus();
    void addTab(DocumentTab * tab, const QString & title);
    void updateTitle();
    void newDocument();
    void open();
    bool save(DocumentTab * tab, bool ask_name);
    bool mayDiscard(DocumentTab * tab);         // offers to save changes

    QTabWidget * tabs_;
    QList< MachineTab * > machines_;
    RegexTab * regex_;
    GrammarTab * grammar_;
    QStringList titles_;
};

#endif
