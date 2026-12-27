//=============================================================================
// regextab.h -- regular expressions: syntax tree, and matching by derivatives
//=============================================================================
#ifndef GUI_REGEXTAB_H
#define GUI_REGEXTAB_H

#include "documenttab.h"
#include "grammar.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QTabWidget;
class StepTable;
class TapeWidget;
class TreeView;

class RegexTab : public DocumentTab
{
    Q_OBJECT

public:
    explicit RegexTab(QWidget * parent = nullptr);

    QString regex() const;
    void setRegex(const QString & text, const QString & input,      // undoable
                  const QString & description = QString());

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
    void start(const QString & text, bool shorthand, const QString & input, const QString & description);
    void textChanged();
    void compute();
    void showStep(int index, int msec);

    QLineEdit * text_;
    QCheckBox * shorthand_;
    // the last change from shorthand to the other notation by setRegex()
    QString before_, after_;
    QLabel * error_;
    TreeView * tree_;
    QTabWidget * info_;
    StepTable * steps_;
    QPlainTextEdit * description_;
    TapeWidget * tape_;
    RunBar * run_;
    core::RegexRun result_;
    bool modified_ = false;
};

#endif
