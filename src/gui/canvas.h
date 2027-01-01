//=============================================================================
// canvas.h
//
// The drawing area for state machines.
//
//   drag a chip from the toolbar, double-click   add a state
//   drag the middle of a state                   move it
//   drag from the edge of a state                connect it to another state
//   double-click a state / a label               rename / edit
//   right-click                                  menu
//
// The canvas owns a core::Machine and keeps the picture in sync with it.
// Every completed user action emits changed(); undo is handled outside, by
// calling setMachine() with an earlier version.
//=============================================================================
#ifndef GUI_CANVAS_H
#define GUI_CANVAS_H

#include "bridge.h"
#include "latex.h"

#include <QGraphicsView>
#include <QHash>
#include <QMap>
#include <QVariantAnimation>

#include <functional>

class StateItem;
class EdgeItem;
class InlineEditor;

// How a computation got to the current step: the moves and states before it.
struct Route
{
    std::vector< core::Fired > moves;
    std::vector< int > states;                  // ids
};

class Canvas : public QGraphicsView
{
    Q_OBJECT

public:
    enum Mode { SELECT, CONNECT };

    // Drag-and-drop payload of the toolbar chips: "state" or "accepting".
    static const char * const MIME;

    explicit Canvas(core::Kind kind, QWidget * parent = nullptr);

    const core::Machine & machine() const { return machine_; }
    void setMachine(const core::Machine & m);
    // The canvas does not show this part of the machine.
    void setDescription(const std::string & text) { machine_.description = text; }
    core::ArrowShapes arrowShapes() const;

    Mode mode() const { return mode_; }
    void setMode(Mode mode);

    void addState(const QPointF & scene_pos, bool accepting);
    void addStateInView(bool accepting);
    void deleteSelection();
    void fit();
    void zoom(qreal factor);

    // Show one step of a computation.  With msec > 0 a token first travels
    // along the moves that were used.  verdict colours the current states.
    // The route is highlighted as well.
    void showStep(const core::Step & step, int msec, const core::Verdict * verdict = nullptr,
                  const Route & route = Route());
    void clearStep();

    // Positions in viewport coordinates (used by the tests).
    QPoint statePoint(int id, bool on_rim = false) const;
    QPoint edgePoint(int from, int to) const;

signals:
    void changed(const QString & what);
    void modeChanged(int mode);

protected:
    void mousePressEvent(QMouseEvent * e) override;
    void mouseMoveEvent(QMouseEvent * e) override;
    void mouseReleaseEvent(QMouseEvent * e) override;
    void mouseDoubleClickEvent(QMouseEvent * e) override;
    void contextMenuEvent(QContextMenuEvent * e) override;
    void wheelEvent(QWheelEvent * e) override;
    void keyPressEvent(QKeyEvent * e) override;
    void resizeEvent(QResizeEvent * e) override;
    void showEvent(QShowEvent * e) override;
    void dragEnterEvent(QDragEnterEvent * e) override;
    void dragMoveEvent(QDragMoveEvent * e) override;
    void dropEvent(QDropEvent * e) override;
    void drawBackground(QPainter * p, const QRectF & r) override;
    void drawForeground(QPainter * p, const QRectF & r) override;

private:
    typedef std::pair< int, int > EdgeKey;

    void sync();
    void route(int moved = -1);         // all edges, or those touching a state
    void routeEdge(EdgeItem * item);
    void routeLoop(EdgeItem * item);
    void placeLabel(EdgeItem * item);
    StateItem * stateAt(const QPoint & view_pos) const;
    EdgeItem * edgeAt(const QPoint & view_pos) const;
    bool onRim(const StateItem * s, const QPoint & view_pos) const;
    void setHover(StateItem * s, bool rim);
    void finishConnect(const QPoint & view_pos);
    void commitMoves();
    void applyStep();

    void editEdge(int from, int to);
    void renameState(int id);
    void openEditor(const QPointF & scene_pos, const QString & text, const QString & hint,
                    bool multiline, std::function< void(const QString &) > commit);

    core::Machine machine_;
    Mode mode_ = SELECT;
    QHash< int, StateItem * > states_;
    QMap< EdgeKey, EdgeItem * > edges_;
    InlineEditor * editor_;

    // the connection being dragged
    int connect_from_ = -1;
    bool connect_moved_ = false;
    QPoint connect_start_;
    QGraphicsPathItem * preview_;
    StateItem * hover_ = nullptr;

    bool panning_ = false;
    QPoint pan_last_;
    bool fit_pending_ = true;

    core::Step step_;
    Route route_;
    bool has_verdict_ = false;
    core::Verdict verdict_ = core::Verdict::REJECTED;
    QVariantAnimation token_;
};

#endif
