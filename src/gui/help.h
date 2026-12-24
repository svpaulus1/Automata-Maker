//=============================================================================
// help.h -- what the symbols in labels, inputs, tables and definitions mean
//=============================================================================
#ifndef GUI_HELP_H
#define GUI_HELP_H

#include <QDialog>

class QTextBrowser;

class SymbolHelp : public QDialog
{
    Q_OBJECT

public:
    explicit SymbolHelp(QWidget * parent = nullptr);

    // Scroll to a kind of automaton; type is DocumentTab::typeName().
    void showSection(const QString & type);
    QString text() const;

private:
    QTextBrowser * browser_;
};

#endif
