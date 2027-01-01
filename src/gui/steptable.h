//=============================================================================
// steptable.h
//
// The table of the steps of a run.  Long cells are cut off; the box below the
// table shows the current step, or the row that was clicked, in full.
//=============================================================================
#ifndef GUI_STEPTABLE_H
#define GUI_STEPTABLE_H

#include <QList>
#include <QSplitter>
#include <QStringList>

#include <vector>

class QPlainTextEdit;
class QTableWidget;

class StepTable : public QSplitter
{
    Q_OBJECT

public:
    // The column `wide` gets the space that is left over (-1: the last one).
    explicit StepTable(const QStringList & columns, int wide = -1, QWidget * parent = nullptr);

    // steps[i] is the step that rows[i] belongs to; by default row i is step i.
    void setRows(const QList< QStringList > & rows, const QList< int > & steps = {});
    void clear() { setRows({}); }
    void showStep(int step);
    // One row for each step from 0 on, and the last one in full; rows[i] counts
    // from the first row of step i.
    void showRoute(const std::vector< int > & rows);

    QTableWidget * table() const { return table_; }
    QString detail() const;

signals:
    void stepClicked(int step, int row);        // row: counted from the first one of the step

private:
    void scrollToStep();
    int firstRow(int step) const;
    QString rowText(int row, int first_column, const QString & separator) const;

    QTableWidget * table_;
    QPlainTextEdit * detail_;
    QList< int > steps_;                        // in increasing order
    int from_ = -1, to_ = -1;                   // the rows to keep in view
};

#endif
