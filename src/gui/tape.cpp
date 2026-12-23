#include "tape.h"
#include "theme.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace
{
    const int CELL = 40, TOP = 12;

    void draw_text(QPainter & p, const QRectF & r, const QString & s, qreal points)
    {
        QFont f = p.font();
        f.setPointSizeF(points);
        while (f.pointSizeF() > 6 && QFontMetricsF(f).horizontalAdvance(s) > r.width() - 6)
            f.setPointSizeF(f.pointSizeF() - 0.5);
        p.setFont(f);
        p.drawText(r, Qt::AlignCenter, s);
    }
}

//=============================================================================
// TapeWidget
//=============================================================================
TapeWidget::TapeWidget(QWidget * parent) : QWidget(parent)
{
    setFixedHeight(100);
    slide_.setEasingCurve(QEasingCurve::InOutQuad);
    connect(&slide_, &QVariantAnimation::valueChanged, this, [this](const QVariant & v)
    {
        shown_ = v.toReal();
        update();
    });
}

void TapeWidget::moveHead(long head, int msec)
{
    slide_.stop();
    head_ = head;
    if (msec <= 0 || std::abs(shown_ - head) > 1.5) shown_ = head;
    else
    {
        slide_.setStartValue(shown_);
        slide_.setEndValue(qreal(head));
        slide_.setDuration(msec);
        slide_.start();
    }
    update();
}

void TapeWidget::showInput(const QStringList & symbols, int consumed, const QString & state, int msec)
{
    machine_ = false;
    has_written_ = false;
    cells_ = symbols;
    origin_ = 0;
    state_ = state;
    moveHead(consumed, msec);
}

void TapeWidget::showTape(const QStringList & cells, long origin, long head, const QString & blank,
                          const QString & state, int msec)
{
    // the only cell a move can change is the one the head was on
    const bool follows = machine_ && std::abs(head - head_) == 1;
    const QString before = cell(head_);
    const long at = head_;
    machine_ = true;
    cells_ = cells;
    origin_ = origin;
    blank_ = blank;
    state_ = state;
    has_written_ = follows && cell(at) != before;
    written_ = at;
    moveHead(head, msec);
}

void TapeWidget::clear()
{
    slide_.stop();
    cells_.clear();
    state_.clear();
    machine_ = false;
    has_written_ = false;
    head_ = origin_ = 0;
    shown_ = 0;
    update();
}

QString TapeWidget::cell(long i) const
{
    if (i >= origin_ && i < origin_ + cells_.size()) return cells_[int(i - origin_)];
    return machine_ ? blank_ : QString();
}

void TapeWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // x of the left side of cell 0
    qreal left;
    if (machine_) left = width() / 2.0 - (shown_ + 0.5) * CELL;
    else
    {
        const qreal total = (cells_.size() + 1) * CELL;
        left = total <= width() - 32 ? 16
               : std::clamp(width() / 2.0 - (shown_ + 0.5) * CELL, width() - 16 - total, 16.0);
    }

    if (!machine_ && cells_.isEmpty())
    {
        p.setPen(theme::MUTED);
        p.drawText(QRectF(state_.isEmpty() ? 16 : 16 + CELL + 14, TOP, width(), CELL), Qt::AlignLeft | Qt::AlignVCenter,
                   state_.isEmpty() ? tr("The input appears here when you run it.") : tr("The input is ε."));
        if (state_.isEmpty()) return;
    }

    const long first = long(std::floor(-left / CELL)), last = long(std::ceil((width() - left) / CELL));
    for (long i = first; i <= last; ++i)
    {
        const QString s = cell(i);
        if (s.isNull()) continue;
        const QRectF r(left + i * CELL, TOP, CELL, CELL);
        const bool current = i == head_, read = !machine_ && i < head_;
        QColor fill = theme::PAPER;
        if (read) fill = theme::PANEL;
        if (machine_ && has_written_ && i == written_) fill = theme::PRIMARY_SOFT;
        if (current) fill = theme::ACTIVE;
        p.setPen(QPen(theme::BORDER, 1));
        p.setBrush(fill);
        p.drawRect(r);
        const bool pale = !current && (read || (machine_ && s == blank_));
        p.setPen(pale ? theme::FAINT : theme::INK);
        draw_text(p, r, s, 13);
    }

    // the head, with the current state on it
    const qreal x = left + (shown_ + 0.5) * CELL, y = TOP + CELL + 4;
    QFont f = font();
    f.setBold(true);
    p.setFont(f);
    const QString s = state_.isEmpty() ? tr("start") : state_;
    const qreal w = std::min(QFontMetricsF(f).horizontalAdvance(s) + 20, width() - 8.0);
    QRectF tag(x - w / 2, y + 9, w, 24);
    tag.moveLeft(std::clamp(tag.left(), 4.0, std::max(4.0, width() - w - 4)));
    QPainterPath head;
    head.moveTo(x, y);
    head.lineTo(x - 9, y + 10);
    head.lineTo(x + 9, y + 10);
    head.closeSubpath();
    p.setPen(Qt::NoPen);
    p.setBrush(theme::INK);
    p.drawPath(head);
    p.drawRoundedRect(tag, 6, 6);
    p.setPen(theme::PAPER);
    p.drawText(tag.adjusted(8, 0, -8, 0), Qt::AlignCenter,
               QFontMetricsF(f).elidedText(s, Qt::ElideRight, w - 16));
}

//=============================================================================
// StackWidget
//=============================================================================
StackWidget::StackWidget(QWidget * parent) : QWidget(parent)
{
    setFixedWidth(96);
}

void StackWidget::setStack(const QStringList & top_first, const QStringList & before)
{
    int same = 0;                               // cells at the bottom that did not change
    while (same < before.size() && same < top_first.size()
           && before[before.size() - 1 - same] == top_first[top_first.size() - 1 - same]) ++same;
    fresh_ = int(top_first.size()) - same;
    stack_ = top_first;
    shown_ = true;
    update();
}

void StackWidget::clear()
{
    stack_.clear();
    shown_ = false;
    update();
}

void StackWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(theme::MUTED);
    p.drawText(QRectF(0, 8, width(), 20), Qt::AlignCenter, tr("Stack"));
    if (!shown_) return;

    const int h = 32, floor_y = height() - 12, room = std::max(1, (floor_y - 58) / h);
    const int n = int(stack_.size()), visible = std::min(n, room);
    p.setPen(QPen(theme::INK, 2));
    p.drawLine(14, floor_y, width() - 14, floor_y);
    if (n == 0)
    {
        p.setPen(theme::MUTED);
        p.drawText(QRectF(0, floor_y - 26, width(), 20), Qt::AlignCenter, tr("empty"));
        return;
    }
    const bool more = visible < n;
    const int y0 = floor_y - visible * h - (more ? 18 : 0);
    for (int i = 0; i < visible; ++i)
    {
        const QRectF r(18, y0 + i * h, width() - 36, h);
        p.setPen(QPen(theme::BORDER, 1));
        p.setBrush(i == 0 ? theme::ACTIVE : i < fresh_ ? theme::PRIMARY_SOFT : theme::PAPER);
        p.drawRect(r);
        p.setPen(theme::INK);
        draw_text(p, r, stack_[i], 12);
    }
    p.setFont(font());
    p.setPen(theme::MUTED);
    p.drawText(QRectF(0, y0 - 20, width(), 18), Qt::AlignCenter, tr("top"));
    if (more) p.drawText(QRectF(0, floor_y - 19, width(), 18), Qt::AlignCenter, tr("%1 more").arg(n - visible));
}
