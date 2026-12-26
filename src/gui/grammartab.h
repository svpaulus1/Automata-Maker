//=============================================================================
// grammartab.h -- context-free grammars: how a word is derived, step by step,
// with the parse tree, the CYK table and shift-reduce parsing
//=============================================================================
#ifndef GUI_GRAMMARTAB_H
#define GUI_GRAMMARTAB_H

#include "documenttab.h"
#include "grammar.h"

class QCheckBox;
class QComboBox;
class QPlainTextEdit;
class QTabWidget;
class QTableWidget;
class QTextBrowser;
class StepTable;
class TreeView;

class GrammarTab : public DocumentTab
{
    Q_OBJECT

public:
    explicit GrammarTab(QWidget * parent = nullptr);

    TreeView * treeView() const { return tree_; }
    QString derivationText() const;

    QString typeName() const override { return "cfg"; }
    RunBar * runBar() const override { return run_; }
    void newDocument() override;
    QJsonObject save() const override;
    void load(const QJsonObject & o) override;
    QStringList exampleTitles() const override;
    void loadExample(int i) override;
    void undo() override;
    void redo() override;
    bool isModified() const override;
    void setSaved() override;

private:
    void start(const QString & text, bool spaced, const QString & input, const QString & description);
    void compute();
    void loadDerivation();
    void showStep(int index, int msec);
    const core::Derivation & derivation() const;
    QString cykHint(int length, int from) const;
    QString formHtml(const core::Derivation & d, int step) const;

    QPlainTextEdit * text_;
    QCheckBox * spaced_;
    QComboBox * order_;
    TreeView * tree_;
    QTabWidget * info_;
    QTextBrowser * lines_;
    QTableWidget * cyk_;
    StepTable * slr_steps_;
    QPlainTextEdit * slr_table_, * description_;
    RunBar * run_;
    core::GrammarRun result_;
};

#endif
