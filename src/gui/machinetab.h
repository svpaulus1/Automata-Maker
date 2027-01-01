//=============================================================================
// machinetab.h -- the tab for DFAs, NFAs, PDAs and Turing machines: canvas,
// settings, conversions, trace, and the tape
//=============================================================================
#ifndef GUI_MACHINETAB_H
#define GUI_MACHINETAB_H

#include "documenttab.h"

#include <QUndoStack>

#include <functional>

class BranchWidget;
class Canvas;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTabWidget;
class StackWidget;
class StepTable;
class TapeWidget;

class MachineTab : public DocumentTab
{
    Q_OBJECT

public:
    explicit MachineTab(core::Kind kind, QWidget * parent = nullptr);

    // Replace the machine as one undoable step (used by conversions).
    void replaceMachine(const core::Machine & m, const QString & input, const QString & report);
    const core::Machine & machine() const;
    Canvas * canvas() const { return canvas_; }
    StepTable * stepTable() const { return steps_; }
    // The drawing as LaTeX: a whole document or only the picture.
    QString latex(bool document) const;

    QString typeName() const override;
    RunBar * runBar() const override { return run_; }
    void newDocument() override;
    QJsonObject save() const override;
    void load(const QJsonObject & o) override;
    QStringList exampleTitles() const override;
    void loadExample(int i) override;
    void undo() override { undo_.undo(); }
    void redo() override { undo_.redo(); }
    bool isModified() const override { return !undo_.isClean(); }
    void setSaved() override { undo_.setClean(); }

private:
    class Change;

    QWidget * buildToolbar();
    QWidget * buildSide();
    void addConversion(class QGridLayout * grid, const QString & text, const QString & tip,
                       std::function< void() > action);

    void start(const core::Machine & m, const QString & input);     // clears undo
    void push(const core::Machine & m, const QString & what);
    void apply(const core::Machine & m);
    void settingsEdited();
    void showDeterminism();
    void viewChanged();
    QString unread(int consumed) const;
    void compute();
    void showStep(int index, int msec);
    void chooseBranch(int step, int branch);
    bool showBranch(int index, int msec);

    core::Kind kind_;
    core::Machine current_;                     // what the undo stack last saw
    core::Trace trace_;
    std::vector< int > route_;                  // PDA: the chosen branch of each step, empty for none
    QUndoStack undo_;

    Canvas * canvas_;
    TapeWidget * tape_;
    StackWidget * stack_ = nullptr;                 // PDA: one of these is visible
    BranchWidget * branches_ = nullptr;
    RunBar * run_;
    QLabel * problems_;
    QLineEdit * alphabet_, * bottom_ = nullptr, * blank_ = nullptr;
    QComboBox * accept_ = nullptr;
    QLabel * type_ = nullptr, * conflicts_ = nullptr;       // PDA: deterministic or not
    QCheckBox * detailed_ = nullptr;                // NFA: single moves, PDA: all branches
    QTabWidget * info_;
    StepTable * steps_;
    QPlainTextEdit * definition_, * description_, * report_;
};

#endif
