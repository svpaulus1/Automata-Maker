//=============================================================================
// tape.h
//
// TapeWidget   the input of a DFA/NFA/PDA with a reading head, or the tape of
//              a Turing machine.  A Turing machine's head stays in the middle
//              and the tape slides underneath it.
// StackWidget  the stack of a PDA, top first
//=============================================================================
#ifndef GUI_TAPE_H
#define GUI_TAPE_H

#include <QStringList>
#include <QVariantAnimation>
#include <QWidget>

class TapeWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TapeWidget(QWidget * parent = nullptr);

    void showInput(const QStringList & symbols, int consumed, const QString & state, int msec);
    void showTape(const QStringList & cells, long origin, long head, const QString & blank,
                  const QString & state, int msec);
    void clear();

    QSize sizeHint() const override { return QSize(400, 100); }
    QSize minimumSizeHint() const override { return QSize(200, 100); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QString cell(long i) const;                 // null if there is no cell
    void moveHead(long head, int msec);

    bool machine_ = false;                      // infinite tape?
    QStringList cells_;
    long origin_ = 0, head_ = 0;
    long written_ = -1;                         // cell changed by the last move
    bool has_written_ = false;
    QString blank_, state_;
    qreal shown_ = 0;                           // head position while sliding
    QVariantAnimation slide_;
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

#endif
