//=============================================================================
// treeview.h -- draws a core::Tree (parse trees, syntax trees), optionally
// growing step by step
//=============================================================================
#ifndef GUI_TREEVIEW_H
#define GUI_TREEVIEW_H

#include "grammar.h"

#include <QWidget>

class TreeView : public QWidget
{
    Q_OBJECT

public:
    explicit TreeView(const QString & empty_text, QWidget * parent = nullptr);

    void setTree(const core::Tree & tree);
    // Show the nodes that exist at this step; `next` is the node that will be
    // expanded next (-1 for none).
    void setStep(int step, int next);

    int visibleNodes() const;                   // used by the tests
    QSize minimumSizeHint() const override { return QSize(240, 160); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void layoutTree();

    QString empty_text_;
    core::Tree tree_;
    std::vector< QPointF > pos_;
    std::vector< double > width_;
    QRectF bounds_;
    int step_ = -1, next_ = -1;                 // step -1: show everything
};

#endif
