#include "treeview.h"
#include "theme.h"

#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <functional>

namespace
{
    const qreal MAX_SCALE = 4;
}

TreeView::TreeView(const QString & empty_text, QWidget * parent)
    : QWidget(parent), empty_text_(empty_text)
{
    buttons_ = new QWidget(this);
    auto * row = new QHBoxLayout(buttons_);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(4);
    auto button = [&](const QString & text, const QString & tip, std::function< void() > action)
    {
        auto * b = new QToolButton;
        b->setObjectName("small");
        b->setText(text);
        b->setToolTip(tip);
        connect(b, &QToolButton::clicked, this, action);
        row->addWidget(b);
    };
    button("−", tr("Zoom out (mouse wheel)"), [this] { zoom(1 / 1.25, rect().center()); });
    button("+", tr("Zoom in (mouse wheel)"), [this] { zoom(1.25, rect().center()); });
    button(tr("Fit"), tr("Show the whole tree (double-click)"), [this] { fit(); });
    buttons_->hide();
}

void TreeView::setTree(const core::Tree & tree)
{
    tree_ = tree;
    step_ = next_ = -1;
    layoutTree();
    buttons_->setVisible(!tree_.empty());
    fit();
}

void TreeView::setStep(int step, int next)
{
    step_ = step;
    next_ = next;
    update();
}

int TreeView::visibleNodes() const
{
    return int(std::count_if(tree_.begin(), tree_.end(), [this](const core::TreeNode & n)
                             { return step_ < 0 || n.step <= step_; }));
}

// Leaves are placed side by side, parents in the middle above their children.
// Every node has the space from where it starts to x for itself and what is
// below it, so nothing can overlap.
void TreeView::layoutTree()
{
    pos_.assign(tree_.size(), QPointF());
    width_.assign(tree_.size(), 0);
    bounds_ = QRectF();
    if (tree_.empty()) return;
    const QFontMetricsF fm(font());
    double x = 0;
    std::function< void(int, double) > shift = [&](int id, double by)
    {
        pos_[id].rx() += by;
        for (int c : tree_[id].children) shift(c, by);
    };
    std::function< void(int, int) > place = [&](int id, int depth)
    {
        const core::TreeNode & n = tree_[id];
        width_[id] = std::max(30.0, fm.horizontalAdvance(QString::fromStdString(n.label)) + 18);
        const double y = depth * 58;
        if (n.children.empty())
        {
            pos_[id] = QPointF(x + width_[id] / 2, y);
            x += width_[id] + 12;
        }
        else
        {
            const double left = x;
            for (int c : n.children) place(c, depth + 1);
            pos_[id] = QPointF((pos_[n.children.front()].x() + pos_[n.children.back()].x()) / 2, y);
            const double out = left - (pos_[id].x() - width_[id] / 2);
            if (out > 0)                        // wider than what is below it
            {
                shift(id, out);
                x += out;
            }
            x = std::max(x, pos_[id].x() + width_[id] / 2 + 12);
        }
    };
    place(0, 0);
    for (std::size_t i = 0; i < tree_.size(); ++i) bounds_ |= nodeRect(int(i));
}

QRectF TreeView::nodeRect(int id) const
{
    return QRectF(pos_[id] - QPointF(width_[id] / 2, 15), QSizeF(width_[id], 30));
}

//-----------------------------------------------------------------------------
// Zooming and moving
//-----------------------------------------------------------------------------
qreal TreeView::fitScale() const
{
    return std::min({1.3, (width() - 40) / bounds_.width(), (height() - 40) / bounds_.height()});
}

QTransform TreeView::view() const
{
    const qreal s = fitScale();
    QTransform t;
    t.translate(rect().center().x() + pan_.x(), std::max(20.0, (height() - bounds_.height() * s) / 2) + pan_.y());
    t.scale(s * zoom_, s * zoom_);
    t.translate(-bounds_.center().x(), -bounds_.top());
    return t;
}

QRectF TreeView::treeRect() const { return view().mapRect(bounds_); }

void TreeView::setView(qreal zoom, const QPointF & pan)
{
    if (tree_.empty()) return;
    zoom_ = std::clamp(zoom, 1.0, std::max(1.0, MAX_SCALE / fitScale()));
    pan_ = zoom_ > 1 ? pan : QPointF();
    if (zoom_ > 1)                              // some of the tree stays in the middle
    {
        const QRectF r = treeRect();
        const QPointF c = rect().center();
        pan_ += QPointF(c.x() - std::clamp(c.x(), r.left(), r.right()), c.y() - std::clamp(c.y(), r.top(), r.bottom()));
    }
    setCursor(zoom_ > 1 ? Qt::OpenHandCursor : Qt::ArrowCursor);
    update();
}

void TreeView::zoom(qreal factor, const QPointF & at)
{
    if (tree_.empty()) return;
    const QPointF point = view().inverted().map(at);
    setView(zoom_ * factor, pan_);
    setView(zoom_, pan_ + at - view().map(point));
}

void TreeView::fit()
{
    setView(1, QPointF());
    update();
}

void TreeView::resizeEvent(QResizeEvent *)
{
    buttons_->adjustSize();
    buttons_->move(width() - buttons_->width() - 8, 8);
    setView(zoom_, pan_);
}

void TreeView::wheelEvent(QWheelEvent * e) { zoom(std::pow(1.0015, e->angleDelta().y()), e->position()); }

void TreeView::mousePressEvent(QMouseEvent * e)
{
    drag_ = e->position();
    if (zoom_ > 1) setCursor(Qt::ClosedHandCursor);
}

void TreeView::mouseMoveEvent(QMouseEvent * e)
{
    if (!(e->buttons() & (Qt::LeftButton | Qt::MiddleButton)) || zoom_ <= 1) return;
    setView(zoom_, pan_ + e->position() - drag_);
    setCursor(Qt::ClosedHandCursor);
    drag_ = e->position();
}

void TreeView::mouseReleaseEvent(QMouseEvent *) { setView(zoom_, pan_); }
void TreeView::mouseDoubleClickEvent(QMouseEvent *) { fit(); }

void TreeView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), theme::PAPER);
    p.setPen(theme::BORDER);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    if (tree_.empty())
    {
        p.setPen(theme::MUTED);
        p.drawText(rect().adjusted(20, 20, -20, -20), Qt::AlignCenter | Qt::TextWordWrap, empty_text_);
        return;
    }

    p.setClipRect(rect().adjusted(1, 1, -1, -1));
    p.setTransform(view(), true);

    auto visible = [&](int id) { return step_ < 0 || tree_[id].step <= step_; };
    for (std::size_t i = 1; i < tree_.size(); ++i)
    {
        if (!visible(int(i))) continue;
        const bool fresh = step_ > 0 && tree_[i].step == step_;
        p.setPen(QPen(fresh ? theme::ACTIVE_INK : theme::FAINT, fresh ? 2.4 : 1.4));
        p.drawLine(pos_[tree_[i].parent] + QPointF(0, 14), pos_[i] - QPointF(0, 14));
    }
    for (std::size_t i = 0; i < tree_.size(); ++i)
    {
        if (!visible(int(i))) continue;
        const core::TreeNode & n = tree_[i];
        const bool fresh = step_ > 0 && n.step == step_;
        const QRectF r(pos_[i] - QPointF(width_[i] / 2, 14), QSizeF(width_[i], 28));
        p.setPen(QPen(int(i) == next_ ? theme::PRIMARY : fresh ? theme::ACTIVE_INK
                      : n.inner ? theme::PRIMARY : theme::BORDER, int(i) == next_ ? 3 : 1.4));
        p.setBrush(fresh ? theme::ACTIVE : n.inner ? theme::PRIMARY_SOFT : theme::PAPER);
        p.drawRoundedRect(r, n.inner ? 14 : 4, n.inner ? 14 : 4);
        p.setPen(theme::INK);
        p.drawText(r, Qt::AlignCenter, QString::fromStdString(n.label));
    }
}
