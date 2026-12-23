#include "treeview.h"
#include "theme.h"

#include <QPainter>

#include <algorithm>
#include <functional>

TreeView::TreeView(const QString & empty_text, QWidget * parent)
    : QWidget(parent), empty_text_(empty_text)
{
}

void TreeView::setTree(const core::Tree & tree)
{
    tree_ = tree;
    step_ = next_ = -1;
    layoutTree();
    update();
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
void TreeView::layoutTree()
{
    pos_.assign(tree_.size(), QPointF());
    width_.assign(tree_.size(), 0);
    bounds_ = QRectF();
    if (tree_.empty()) return;
    const QFontMetricsF fm(font());
    double x = 0;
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
            for (int c : n.children) place(c, depth + 1);
            pos_[id] = QPointF((pos_[n.children.front()].x() + pos_[n.children.back()].x()) / 2, y);
            x = std::max(x, pos_[id].x() + width_[id] / 2 + 12);
        }
        bounds_ |= QRectF(pos_[id] - QPointF(width_[id] / 2, 15), QSizeF(width_[id], 30));
    };
    place(0, 0);
}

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

    const qreal s = std::min({1.3, (width() - 40) / bounds_.width(), (height() - 40) / bounds_.height()});
    p.translate(rect().center().x(), std::max(20.0, (height() - bounds_.height() * s) / 2));
    p.scale(s, s);
    p.translate(-bounds_.center().x(), -bounds_.top());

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
