#include "tape.h"
#include "theme.h"

#include <QCoreApplication>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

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

    // A stack that stands on the bottom of area.
    void draw_stack(QPainter & p, const QRectF & area, const QStringList & stack, int fresh)
    {
        const QFont font = p.font();
        const int h = 32, room = std::max(1, int(area.height() - 38) / h);
        const int n = int(stack.size()), visible = std::min(n, room);
        const qreal x = area.left(), w = area.width(), floor_y = area.bottom();
        p.setPen(QPen(theme::INK, 2));
        p.drawLine(QPointF(x + 14, floor_y), QPointF(x + w - 14, floor_y));
        if (n == 0)
        {
            p.setPen(theme::MUTED);
            p.drawText(QRectF(x, floor_y - 26, w, 20), Qt::AlignCenter, QObject::tr("empty"));
            return;
        }
        const bool more = visible < n;
        const qreal y0 = floor_y - visible * h - (more ? 18 : 0);
        for (int i = 0; i < visible; ++i)
        {
            const QRectF r(x + 18, y0 + i * h, w - 36, h);
            p.setPen(QPen(theme::BORDER, 1));
            p.setBrush(i == 0 ? theme::ACTIVE : i < fresh ? theme::PRIMARY_SOFT : theme::PAPER);
            p.drawRect(r);
            p.setPen(theme::INK);
            draw_text(p, r, stack[i], 12);
        }
        p.setFont(font);
        p.setPen(theme::MUTED);
        p.drawText(QRectF(x, y0 - 20, w, 18), Qt::AlignCenter, QObject::tr("top"));
        if (more) p.drawText(QRectF(x, floor_y - 19, w, 18), Qt::AlignCenter, QObject::tr("%1 more").arg(n - visible));
    }
}

//=============================================================================
// TapeWidget
//=============================================================================
TapeWidget::TapeWidget(QWidget * parent) : QWidget(parent)
{
    setFixedHeight(106);
    bar_ = new QScrollBar(Qt::Horizontal, this);
    bar_->setObjectName("tape");
    bar_->setSingleStep(CELL);
    bar_->hide();
    connect(bar_, &QScrollBar::valueChanged, this, [this](int value)
    {
        slide_.stop();
        shown_ = head_;
        scrolled_ = true;
        middle_ = qreal(value) / CELL;
        update();
    });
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
    scrolled_ = false;
    if (msec <= 0 || std::abs(shown_ - head) > 1.5) shown_ = head;
    else
    {
        slide_.setStartValue(shown_);
        slide_.setEndValue(qreal(head));
        slide_.setDuration(msec);
        slide_.start();
    }
    updateBar();
    update();
}

std::pair< qreal, qreal > TapeWidget::range() const
{
    const qreal half = width() / 2.0 / CELL;
    qreal low = half - 16.0 / CELL - 0.5, high = cells_.size() + 0.5 + 16.0 / CELL - half;
    if (!machine_) return {low, std::max(low, high)};
    // the tape has no ends, but there are only blanks beyond the written part
    low = std::min< long >(origin_, head_) + low;
    high = std::max< long >(origin_ + cells_.size(), head_ + 1) - 1 + 0.5 + 16.0 / CELL - half;
    return {std::min< qreal >(low, head_), std::max< qreal >(high, head_)};
}

void TapeWidget::updateBar()
{
    const auto r = range();
    const QSignalBlocker quiet(bar_);
    bar_->setRange(int(std::floor(r.first * CELL)), int(std::ceil(r.second * CELL)));
    bar_->setPageStep(width());
    bar_->setValue(int(std::lround((scrolled_ ? middle_ : qreal(head_)) * CELL)));
    bar_->setVisible(!cells_.isEmpty() && r.second - r.first > 0.05);
    setCursor(bar_->isVisibleTo(this) ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

void TapeWidget::resizeEvent(QResizeEvent *)
{
    bar_->setGeometry(12, height() - 11, width() - 24, 10);
    updateBar();
}

void TapeWidget::wheelEvent(QWheelEvent * e)
{
    if (bar_->isVisible()) QCoreApplication::sendEvent(bar_, e);
}

void TapeWidget::mousePressEvent(QMouseEvent * e)
{
    drag_ = int(e->position().x());
    if (bar_->isVisible()) setCursor(Qt::ClosedHandCursor);
}

void TapeWidget::mouseMoveEvent(QMouseEvent * e)
{
    if (!(e->buttons() & Qt::LeftButton) || !bar_->isVisible()) return;
    const int x = int(e->position().x());
    bar_->setValue(bar_->value() - (x - drag_));
    drag_ = x;
}

void TapeWidget::mouseReleaseEvent(QMouseEvent *) { updateBar(); }

void TapeWidget::showInput(const QStringList & symbols, int consumed, const QString & state, int msec)
{
    machine_ = false;
    has_written_ = false;
    heads_.clear();
    cells_ = symbols;
    origin_ = 0;
    state_ = state;
    moveHead(consumed, msec);
}

void TapeWidget::showHeads(const QStringList & symbols, const QMap< int, int > & branches, int msec)
{
    // the head that is furthest along is the one that is kept in view
    showInput(symbols, branches.isEmpty() ? 0 : branches.lastKey(), tr("start"), msec);
    heads_ = branches;
}

void TapeWidget::showTape(const QStringList & cells, long origin, long head, const QString & blank,
                          const QString & state, int msec)
{
    // the only cell a move can change is the one the head was on
    const bool follows = machine_ && std::abs(head - head_) <= 1;
    const QString before = cell(head_);
    const long at = head_;
    machine_ = true;
    heads_.clear();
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
    heads_.clear();
    cells_.clear();
    state_.clear();
    machine_ = false;
    has_written_ = false;
    head_ = origin_ = 0;
    shown_ = 0;
    scrolled_ = false;
    updateBar();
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
    const auto r = range();
    const qreal middle = scrolled_ ? std::clamp(middle_, r.first, r.second)
                         : machine_ ? shown_ : std::clamp(shown_, r.first, r.second);
    const qreal left = width() / 2.0 - (middle + 0.5) * CELL;

    if (!machine_ && cells_.isEmpty())
    {
        p.setPen(theme::MUTED);
        p.drawText(QRectF(state_.isEmpty() ? 16 : 16 + CELL + 14, TOP, width(), CELL), Qt::AlignLeft | Qt::AlignVCenter,
                   state_.isEmpty() ? tr("The input appears here when you run it.") : tr("The input is empty (ε)."));
        if (state_.isEmpty()) return;
    }

    const long first = long(std::floor(-left / CELL)), last = long(std::ceil((width() - left) / CELL));
    for (long i = first; i <= last; ++i)
    {
        const QString s = cell(i);
        if (s.isNull()) continue;
        const QRectF box(left + i * CELL, TOP, CELL, CELL);
        const bool current = heads_.isEmpty() ? i == head_ : heads_.contains(int(i));
        const bool read = !machine_ && i < (heads_.isEmpty() ? head_ : heads_.firstKey());
        QColor fill = theme::PAPER;
        if (read) fill = theme::PANEL;
        if (machine_ && has_written_ && i == written_) fill = theme::PRIMARY_SOFT;
        if (current) fill = theme::ACTIVE;
        p.setPen(QPen(theme::BORDER, 1));
        p.setBrush(fill);
        p.drawRect(box);
        const bool pale = !current && (read || (machine_ && s == blank_));
        p.setPen(pale ? theme::FAINT : theme::INK);
        draw_text(p, box, s, 13);
    }

    // a head with some text on it
    QFont f = font();
    f.setBold(true);
    p.setFont(f);
    auto draw_head = [&](qreal at, const QString & name, qreal pad)
    {
        const qreal x = left + (at + 0.5) * CELL, y = TOP + CELL + 4;
        const bool before = x < 0, after = x > width();         // out of view: only the way to it
        const QString text = before ? "◂ " + name : after ? name + " ▸" : name;
        const qreal w = std::min(QFontMetricsF(f).horizontalAdvance(text) + 2 * pad + 4, width() - 8.0);
        QRectF tag(x - w / 2, y + 9, w, 24);
        tag.moveLeft(std::clamp(tag.left(), 4.0, std::max(4.0, width() - w - 4)));
        QPainterPath head;
        head.moveTo(x, y);
        head.lineTo(x - 9, y + 10);
        head.lineTo(x + 9, y + 10);
        head.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(theme::INK);
        if (!before && !after) p.drawPath(head);
        p.drawRoundedRect(tag, 6, 6);
        p.setPen(theme::PAPER);
        p.drawText(tag.adjusted(pad, 0, -pad, 0), Qt::AlignCenter,
                   QFontMetricsF(f).elidedText(text, Qt::ElideRight, w - 2 * pad));
    };
    if (heads_.isEmpty()) { draw_head(shown_, state_.isEmpty() ? tr("start") : state_, 8); return; }
    for (auto it = heads_.begin(); it != heads_.end(); ++it)    // neighbours must not overlap
        draw_head(it.key(), it.value() < 100 ? QString::number(it.value()) : tr("99+"), it.value() < 10 ? 8 : 4);
    p.setFont(font());
    p.setPen(theme::MUTED);
    p.drawText(QRectF(left + (cells_.size() + 1) * CELL + 8, TOP + CELL + 13, width(), 24),
               Qt::AlignLeft | Qt::AlignVCenter, tr("branches at each position"));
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
    if (shown_) draw_stack(p, QRectF(0, 20, width(), height() - 32), stack_, fresh_);
}

//=============================================================================
// BranchWidget
//=============================================================================
namespace
{
    const int COLUMN = 92, MAX_COLUMNS = 60;
}

class BranchWidget::Columns : public QWidget
{
public:
    Columns(const QList< BranchView > & branches, const int & chosen) : branches_(branches), chosen_(chosen) {}

    void refresh()
    {
        const int n = int(branches_.size());
        setFixedWidth(std::max(1, std::min(n, MAX_COLUMNS) * COLUMN + (n > MAX_COLUMNS ? 2 * COLUMN : 0)));
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QFont plain = font();
        QFont bold = plain;
        bold.setBold(true);
        const int n = std::min(int(branches_.size()), MAX_COLUMNS);
        auto line = [&](int x, int y, const QString & s, const QColor & c, const QFont & f)
        {
            p.setFont(f);
            p.setPen(c);
            p.drawText(QRectF(x + 4, y, COLUMN - 8, 20), Qt::AlignCenter,
                       QFontMetricsF(f).elidedText(s, Qt::ElideRight, COLUMN - 10));
        };
        for (int i = 0; i < n; ++i)
        {
            const BranchView & b = branches_[i];
            const int x = i * COLUMN;
            if (i > 0)
            {
                p.setPen(QPen(theme::BORDER, 1));
                p.drawLine(x, 6, x, height() - 6);
            }
            if (i == chosen_)
            {
                p.setPen(QPen(theme::PRIMARY, 2));
                p.setBrush(theme::PRIMARY_SOFT);
                p.drawRoundedRect(QRectF(x + 2, 1, COLUMN - 4, height() - 2), 6, 6);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(b.accepts ? theme::GOOD_SOFT : b.end.isEmpty() ? theme::ACTIVE : theme::BORDER);
            p.drawRoundedRect(QRectF(x + 8, 4, COLUMN - 16, 24), 6, 6);
            line(x, 6, b.state, theme::INK, bold);
            line(x, 30, b.unread, theme::MUTED, plain);
            line(x, 48, b.end, b.accepts ? theme::GOOD : theme::BAD, bold);
            p.setFont(plain);
            draw_stack(p, QRectF(x, 66, COLUMN, height() - 76), b.stack, 0);
        }
        if (branches_.size() > n)
        {
            p.setFont(plain);
            p.setPen(theme::MUTED);
            p.drawText(QRectF(n * COLUMN + 10, 4, 2 * COLUMN - 20, 80), Qt::AlignLeft | Qt::TextWordWrap,
                       tr("%1 more branches are listed under Steps.").arg(branches_.size() - n));
        }
    }

private:
    const QList< BranchView > & branches_;
    const int & chosen_;
};

BranchWidget::BranchWidget(QWidget * parent) : QWidget(parent)
{
    setFixedWidth(3 * COLUMN + 14);
    title_ = new QLabel;
    title_->setObjectName("heading");
    title_->setAlignment(Qt::AlignCenter);
    hint_ = new QLabel;
    hint_->setObjectName("hint");
    hint_->setAlignment(Qt::AlignCenter);
    hint_->setWordWrap(true);
    columns_ = new Columns(branches_, chosen_);
    columns_->installEventFilter(this);
    scroll_ = new QScrollArea;
    scroll_->setFrameShape(QFrame::NoFrame);
    scroll_->setWidgetResizable(true);
    scroll_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll_->setWidget(columns_);
    auto * box = new QVBoxLayout(this);
    box->setContentsMargins(6, 8, 6, 4);
    box->setSpacing(4);
    box->addWidget(title_);
    box->addWidget(scroll_, 1);
    box->addWidget(hint_);
    clear();
}

bool BranchWidget::eventFilter(QObject * o, QEvent * e)
{
    if (o == columns_ && e->type() == QEvent::MouseButtonPress)
    {
        const int i = int(static_cast< QMouseEvent * >(e)->position().x()) / COLUMN;
        if (i < std::min(count(), MAX_COLUMNS)) emit branchClicked(i);
        return true;
    }
    return QWidget::eventFilter(o, e);
}

QPoint BranchWidget::branchPoint(int branch) const
{
    return columns_->mapTo(this, QPoint(branch * COLUMN + COLUMN / 2, 16));
}

void BranchWidget::setBranches(const QList< BranchView > & branches, int chosen)
{
    branches_ = branches;
    chosen_ = chosen;
    hint_->setText(branches.isEmpty() ? QString()
                   : chosen < 0 ? tr("Click a branch to see its route.") : tr("Click it again to see all branches."));
    columns_->setCursor(branches.isEmpty() ? Qt::ArrowCursor : Qt::PointingHandCursor);
    title_->setText(branches.isEmpty() ? tr("Guesses")
                    : branches.size() == 1 ? tr("1 branch") : tr("%1 branches").arg(branches.size()));
    columns_->refresh();
    int show = 0;                               // the chosen one or the one that accepts, if any
    for (int i = 0; i < std::min(int(branches.size()), MAX_COLUMNS); ++i) if (branches[i].accepts) show = i;
    if (chosen >= 0) show = std::min(chosen, MAX_COLUMNS - 1);
    scroll_->horizontalScrollBar()->setValue(show > 2 ? (show - 1) * COLUMN : 0);
}
