//=============================================================================
// regextab.h -- regular expressions: syntax tree, and matching by derivatives
//=============================================================================
#ifndef GUI_REGEXTAB_H
#define GUI_REGEXTAB_H

#include "documenttab.h"
#include "grammar.h"

class QLabel;
class QLineEdit;
class QTableWidget;
class TapeWidget;
class TreeView;

class RegexTab : public DocumentTab
{
    Q_OBJECT

public:
    explicit RegexTab(QWidget * parent = nullptr);

    QString regex() const;
    void setRegex(const QString & text, const QString & input);     // undoable

    QString typeName() const override { return "regex"; }
    RunBar * runBar() const override { return run_; }
    void newDocument() override;
    QJsonObject save() const override;
    void load(const QJsonObject & o) override;
    QStringList exampleTitles() const override;
    void loadExample(int i) override;
    void undo() override;
    void redo() override;
    bool isModified() const override { return modified_; }
    void setSaved() override { setModified(false); }

private:
    void setModified(bool on);
    void start(const QString & text, const QString & input);
    void textChanged();
    void compute();
    void showStep(int index, int msec);

    QLineEdit * text_;
    QLabel * error_;
    TreeView * tree_;
    QTableWidget * steps_;
    TapeWidget * tape_;
    RunBar * run_;
    core::RegexRun result_;
    bool modified_ = false;
};

#endif
