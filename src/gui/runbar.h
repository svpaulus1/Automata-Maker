//=============================================================================
// runbar.h
//
// The strip at the bottom of every tab: input, run button, playback controls
// and the verdict.  It knows nothing about automata: the tab computes a run
// when asked to (runRequested), calls load() with the number of steps, and
// shows step i when stepChanged(i) arrives.
//=============================================================================
#ifndef GUI_RUNBAR_H
#define GUI_RUNBAR_H

#include "bridge.h"

#include <QTimer>
#include <QWidget>

class QLabel;
class QLineEdit;
class QSlider;
class QToolButton;

class RunBar : public QWidget
{
    Q_OBJECT

public:
    explicit RunBar(QWidget * parent = nullptr);

    QString input() const;
    void setInput(const QString & text);

    // The result of a run: steps 0 .. count - 1.  With count == 0 there is
    // nothing to step through and the verdict is shown right away.
    void load(int count, core::Verdict verdict, const QString & summary);
    void showError(const QString & message);
    // Forget the run, e.g. because the machine was edited.
    void reset();

    int index() const { return index_; }
    int count() const { return count_; }
    bool isPlaying() const { return timer_.isActive(); }
    QString verdictText() const;

public slots:
    void run();                                 // from the start, animated
    void togglePlay();
    void stepForward();
    void stepBack();
    void toStart();
    void toEnd();
    void goTo(int index);
    void setSpeed(int speed);                   // 1 (slow) .. 10 (fast)

signals:
    void runRequested();
    // msec: how long the change may be animated, 0 for not at all
    void stepChanged(int index, int msec);

private:
    bool ensureLoaded();
    void show(int index, int msec);
    void refresh();
    int interval() const;

    QLineEdit * input_;
    QToolButton * first_, * back_, * play_, * next_, * last_;
    QSlider * speed_;
    QLabel * position_, * badge_, * summary_;
    QTimer timer_;
    int count_ = 0, index_ = -1;
    bool loaded_ = false, error_ = false;
    core::Verdict verdict_ = core::Verdict::REJECTED;
    QString text_;
};

#endif
