//=============================================================================
// treeview.h -- draws a core::Tree (parse trees, syntax trees), optionally
// growing step by step.  The wheel zooms, dragging moves the tree.
//=============================================================================
#ifndef GUI_TREEVIEW_H
#define GUI_TREEVIEW_H

#include "grammar.h"

#include <QWidget>

class QToolButton;

class TreeView : public QWidget
{
    Q_OBJECT

public:
    explicit TreeView(const QString & empty_text, QWidget * parent = nullptr);

    void setTree(const core::Tree & tree);
    // Show the nodes that exist at this step; `next` is the node that will be
    // expanded next (-1 for none).
    void setStep(int step, int next);

    void zoom(qreal factor, const QPointF & at);    // `at` stays where it is
    void fit();                                     // show the whole tree

    int visibleNodes() const;                   // used by the tests
    QRectF treeRect() const;                    // where the tree is in the widget
    QRectF nodeRect(int id) const;              // before zooming and moving
    QSize minimumSizeHint() const override { return QSize(240, 160); }

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void wheelEvent(QWheelEvent * e) override;
    void mousePressEvent(QMouseEvent * e) override;
    void mouseMoveEvent(QMouseEvent * e) override;
    void mouseReleaseEvent(QMouseEvent * e) override;
    void mouseDoubleClickEvent(QMouseEvent * e) override;

private:
    void layoutTree();
    qreal fitScale() const;
    QTransform view() const;                    // tree -> widget
    void setView(qreal zoom, const QPointF & pan);

    QString empty_text_;
    core::Tree tree_;
    std::vector< QPointF > pos_;
    std::vector< double > width_;
    QRectF bounds_;
    int step_ = -1, next_ = -1;                 // step -1: show everything

    qreal zoom_ = 1;                            // 1: the whole tree fits
    QPointF pan_, drag_;
    QWidget * buttons_;
};

#endif
