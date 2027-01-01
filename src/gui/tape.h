//=============================================================================
// tape.h
//
// TapeWidget   the input of a DFA/NFA/PDA with a reading head, or the tape of
//              a Turing machine.  A Turing machine's head stays in the middle
//              and the tape slides underneath it.
// StackWidget  the stack of a PDA, top first
// BranchWidget the state, unread input and stack of every branch of a PDA
//=============================================================================
#ifndef GUI_TAPE_H
#define GUI_TAPE_H

#include <QList>
#include <QMap>
#include <QStringList>
#include <QVariantAnimation>
#include <QWidget>

class QScrollBar;

// The head stays in view.  A tape that is too long can be scrolled; the next
// step brings the head back.
class TapeWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TapeWidget(QWidget * parent = nullptr);

    void showInput(const QStringList & symbols, int consumed, const QString & state, int msec);
    // Several heads: how many branches are at each position.
    void showHeads(const QStringList & symbols, const QMap< int, int > & branches, int msec);
    void showTape(const QStringList & cells, long origin, long head, const QString & blank,
                  const QString & state, int msec);
    void clear();

    QSize sizeHint() const override { return QSize(400, 100); }
    QSize minimumSizeHint() const override { return QSize(200, 100); }

    QScrollBar * scrollBar() const { return bar_; }

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void wheelEvent(QWheelEvent * e) override;
    void mousePressEvent(QMouseEvent * e) override;
    void mouseMoveEvent(QMouseEvent * e) override;
    void mouseReleaseEvent(QMouseEvent * e) override;

private:
    QString cell(long i) const;                 // null if there is no cell
    std::pair< qreal, qreal > range() const;    // positions that can be in the middle
    void updateBar();
    void moveHead(long head, int msec);

    bool machine_ = false;                      // infinite tape?
    QStringList cells_;
    long origin_ = 0, head_ = 0;
    long written_ = -1;                         // cell changed by the last move
    bool has_written_ = false;
    QString blank_, state_;
    QMap< int, int > heads_;                    // empty if there is only head_
    qreal shown_ = 0;                           // head position while sliding
    QVariantAnimation slide_;
    QScrollBar * bar_;                          // hidden if everything is in view
    bool scrolled_ = false;                     // by the user, away from the head
    qreal middle_ = 0;                          // the position in the middle if so
    int drag_ = 0;
};

class StackWidget : public QWidget
{
    Q_OBJECT

public:
    explicit StackWidget(QWidget * parent = nullptr);
    // before: the stack one step earlier; newly pushed cells are tinted
    void setStack(const QStringList & top_first, const QStringList & before);
    void clear();

    QSize sizeHint() const override { return QSize(96, 200); }
    QSize minimumSizeHint() const override { return QSize(96, 120); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QStringList stack_;
    int fresh_ = 0;                             // cells pushed by the last move
    bool shown_ = false;
};

struct BranchView
{
    QString state, unread, end;                 // end: empty if the branch goes on
    QStringList stack;                          // top first
    bool accepts = false;
};

class BranchWidget : public QWidget
{
    Q_OBJECT

public:
    explicit BranchWidget(QWidget * parent = nullptr);
    // chosen: the branch whose route is shown, -1 for none
    void setBranches(const QList< BranchView > & branches, int chosen = -1);
    void clear() { setBranches({}); }
    int count() const { return int(branches_.size()); }
    int chosen() const { return chosen_; }
    QPoint branchPoint(int branch) const;       // where to click (used by the tests)

signals:
    void branchClicked(int branch);

protected:
    bool eventFilter(QObject * o, QEvent * e) override;

private:
    class Columns;

    QList< BranchView > branches_;
    int chosen_ = -1;
    class QLabel * title_, * hint_;
    class QScrollArea * scroll_;
    Columns * columns_;
};

#endif
