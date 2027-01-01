#include "canvas.h"
#include "layout.h"
#include "theme.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QFrame>
#include <QGraphicsItem>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

using core::Kind;
using core::STATE_RADIUS;

namespace
{
    const qreal PI = 3.14159265358979323846;
    const qreal RIM = 9;                        // width of the "connect" zone

    QPointF unit(const QPointF & v)
    {
        const qreal len = std::hypot(v.x(), v.y());
        return len < 1e-9 ? QPointF(1, 0) : v / len;
    }

    QFont label_font()
    {
        QFont f = QApplication::font();
        f.setPointSizeF(f.pointSizeF() + 0.5);
        return f;
    }
}

const char * const Canvas::MIME = "application/x-automata-state";

//=============================================================================
// StateItem: a circle, or a pill if the name is long
//=============================================================================
class StateItem : public QGraphicsItem
{
public:
    enum { Type = UserType + 1 };
    enum Look { PLAIN, WAITING, VISITED, ACTIVE, GOOD, BAD };

    explicit StateItem(int id) : id(id)
    {
        setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
        setZValue(2);
    }

    int type() const override { return Type; }

    void set(const core::State & s, bool is_start)
    {
        prepareGeometryChange();
        name = QString::fromStdString(s.name);
        accepting = s.accepting;
        start = is_start;
        half = core::state_width(s.name) / 2;
        setPos(s.x, s.y);
        update();
    }

    void setLook(Look l) { if (look != l) { look = l; update(); } }
    void setRimHover(bool on) { if (rim_hover != on) { rim_hover = on; update(); } }

    // distance from the outline; negative inside
    qreal outside(const QPointF & scene_p) const
    {
        const QPointF p = scene_p - pos();
        const qreal core = half - STATE_RADIUS;
        const qreal dx = std::max(std::abs(p.x()) - core, 0.0);
        return std::hypot(dx, p.y()) - STATE_RADIUS;
    }

    QRectF sceneBody() const { return body().translated(pos()); }
    QRectF body() const { return QRectF(-half, -STATE_RADIUS, 2 * half, 2 * STATE_RADIUS); }

    QRectF boundingRect() const override
    {
        return body().adjusted(start ? -46 : -8, -8, 8, 8);
    }

    QPainterPath shape() const override
    {
        QPainterPath p;
        p.addRoundedRect(body().adjusted(-3, -3, 3, 3), STATE_RADIUS + 3, STATE_RADIUS + 3);
        return p;
    }

    void paint(QPainter * p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        const qreal r = STATE_RADIUS;
        p->setRenderHint(QPainter::Antialiasing);
        if (start)
        {
            p->setPen(QPen(theme::INK, 2, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(QPointF(-half - 40, 0), QPointF(-half - 8, 0));
            QPolygonF head;
            head << QPointF(-half - 1, 0) << QPointF(-half - 12, -5.5) << QPointF(-half - 12, 5.5);
            p->setPen(Qt::NoPen);
            p->setBrush(theme::INK);
            p->drawPolygon(head);
        }
        if (isSelected())
        {
            p->setPen(QPen(theme::PRIMARY_SOFT, 7));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(body(), r, r);
        }
        QColor fill = theme::PAPER, line = isSelected() ? theme::PRIMARY : theme::INK;
        if (look == WAITING || look == VISITED) fill = theme::WAITING;
        if (look == ACTIVE) fill = theme::ACTIVE;
        if (look == GOOD) { fill = theme::GOOD_SOFT; line = theme::GOOD; }
        if (look == BAD) { fill = theme::BAD_SOFT; line = theme::BAD; }
        p->setPen(QPen(rim_hover ? theme::PRIMARY : line, rim_hover ? 4 : 2,
                       look == WAITING ? Qt::DashLine : Qt::SolidLine));
        p->setBrush(fill);
        p->drawRoundedRect(body(), r, r);
        if (accepting)
        {
            p->setPen(QPen(line, 1.6));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(body().adjusted(5, 5, -5, -5), r - 5, r - 5);
        }
        p->setPen(theme::INK);
        p->setFont(label_font());
        p->drawText(body(), Qt::AlignCenter, name);
    }

    const int id;
    QString name;
    bool accepting = false, start = false, rim_hover = false;
    Look look = PLAIN;
    qreal half = STATE_RADIUS;                  // half of the width
};

//=============================================================================
// EdgeItem: a curved arrow with its moves as a label
//=============================================================================
class EdgeItem : public QGraphicsItem
{
public:
    enum { Type = UserType + 2 };

    EdgeItem(int from, int to) : from(from), to(to)
    {
        setFlag(ItemIsSelectable);
        setZValue(1);
    }

    int type() const override { return Type; }

    void setRules(Kind kind, const std::vector< core::Rule > & rules)
    {
        prepareGeometryChange();
        lines.clear();
        line_rules.clear();
        if (kind == Kind::DFA || kind == Kind::NFA)
        {
            // symbols share lines, wrapped so that long lists stay compact
            for (const core::LabelPart & part : core::label_parts(kind, rules))
            {
                const QString s = QString::fromStdString(part.text);
                if (lines.isEmpty() || lines.back().size() + s.size() > 22)
                {
                    if (!lines.isEmpty()) lines.back() += ",";
                    lines << s;
                    line_rules.push_back({});
                }
                else lines.back() += ", " + s;
                for (int i = part.first; i <= part.last; ++i) line_rules.back().insert(i);
            }
        }
        else
            for (const core::LabelPart & part : core::label_parts(kind, rules))
            {
                lines << QString::fromStdString(part.text);
                line_rules.push_back({});
                for (int i = part.first; i <= part.last; ++i) line_rules.back().insert(i);
            }
        const QFontMetricsF fm(label_font());
        qreal w = 0;
        for (const QString & s : lines) w = std::max(w, fm.horizontalAdvance(s));
        line_height = fm.height();
        label_size = QSizeF(w + 10, line_height * lines.size() + 4);
        update();
    }

    // curve must already be cut at the outlines of the two states
    void setCurve(const QPainterPath & curve)
    {
        prepareGeometryChange();
        path = curve;
        points.clear();
        for (int i = 0; i <= 24; ++i) points.push_back(path.pointAtPercent(i / 24.0));

        // aim the head along the last few pixels of the curve
        const QPointF tip = points.back();
        const QPointF before = path.pointAtPercent(path.percentAtLength(std::max(0.0, path.length() - 11)));
        const QPointF d = unit(tip - before), n(-d.y(), d.x());
        head.clear();
        head << tip << tip - d * 12 + n * 5.5 << tip - d * 12 - n * 5.5;
        update();
    }

    // The label next to point i of the curve, on its left (side = 1) or
    // right (side = -1).
    QRectF labelAt(int i, int side) const
    {
        const QPointF d = unit(points[std::min(i + 1, 24)] - points[std::max(i - 1, 0)]);
        const QPointF out = QPointF(d.y(), -d.x()) * side;
        const QPointF half(label_size.width() / 2, label_size.height() / 2);
        const qreal push = std::abs(out.x()) * half.x() + std::abs(out.y()) * half.y() + 4;
        return QRectF(points[i] + out * push - half, label_size);
    }

    void setLabel(const QRectF & r) { prepareGeometryChange(); label = r; update(); }

    void setFired(const std::set< int > & rules) { if (fired != rules) { fired = rules; update(); } }
    void setToken(qreal t) { token = t; update(); }     // 0..1, negative: none

    QRectF boundingRect() const override
    {
        return path.boundingRect().united(label).united(head.boundingRect()).adjusted(-10, -10, 10, 10);
    }

    QPainterPath shape() const override
    {
        QPainterPathStroker s;
        s.setWidth(14);
        QPainterPath p = s.createStroke(path);
        p.addRect(label);
        return p;
    }

    void paint(QPainter * p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        p->setRenderHint(QPainter::Antialiasing);
        const bool hot = !fired.empty();
        const QColor c = isSelected() ? theme::PRIMARY : hot ? theme::ACTIVE_INK : theme::INK;
        p->setPen(QPen(c, hot || isSelected() ? 2.8 : 1.8, Qt::SolidLine, Qt::RoundCap));
        p->setBrush(Qt::NoBrush);
        p->drawPath(path);
        p->setPen(Qt::NoPen);
        p->setBrush(c);
        p->drawPolygon(head);

        QColor back = theme::PAPER;
        back.setAlpha(225);
        p->setBrush(back);
        p->drawRoundedRect(label, 4, 4);
        p->setFont(label_font());
        for (int i = 0; i < lines.size(); ++i)
        {
            const QRectF row(label.left(), label.top() + 2 + i * line_height, label.width(), line_height);
            bool lit = false;
            for (int r : fired) lit = lit || line_rules[i].count(r) > 0;
            if (lit)
            {
                p->setPen(Qt::NoPen);
                p->setBrush(theme::ACTIVE);
                p->drawRoundedRect(row, 4, 4);
            }
            p->setPen(isSelected() ? theme::PRIMARY : theme::INK);
            p->drawText(row, Qt::AlignCenter, lines[i]);
        }
        if (token >= 0)
        {
            p->setPen(QPen(theme::ACTIVE_INK, 1.5));
            p->setBrush(theme::ACTIVE);
            p->drawEllipse(path.pointAtPercent(std::min(token, 1.0)), 7, 7);
        }
    }

    const int from, to;
    QPainterPath path;
    std::vector< QPointF > points;              // 25 points along the path
    QPolygonF head;
    QRectF label;
    QSizeF label_size;
    core::ArrowShape form;                      // the same in TikZ's terms

private:
    QStringList lines;
    std::vector< std::set< int > > line_rules;  // which rules are on a line
    qreal line_height = 0, token = -1;
    std::set< int > fired;
};

//=============================================================================
// InlineEditor: the little text box for labels and names.
// Enter saves, Esc cancels; clicking elsewhere saves if the text is valid.
//=============================================================================
class InlineEditor : public QFrame
{
public:
    explicit InlineEditor(QWidget * parent) : QFrame(parent)
    {
        setObjectName("inline");
        setStyleSheet("#inline { background: #ffffff; border: 1px solid #1f6f8b; border-radius: 8px; }"
                      "QPlainTextEdit { border: none; }");
        auto * box = new QVBoxLayout(this);
        box->setContentsMargins(6, 6, 6, 6);
        box->setSpacing(2);
        text_ = new QPlainTextEdit;
        text_->setTabChangesFocus(true);
        text_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        text_->setLineWrapMode(QPlainTextEdit::NoWrap);
        hint_ = new QLabel;
        hint_->setWordWrap(true);
        hint_->setTextFormat(Qt::PlainText);
        box->addWidget(text_);
        box->addWidget(hint_);
        text_->installEventFilter(this);
        hide();
    }

    void open(const QPoint & center, const QString & text, const QString & hint, bool multiline,
              std::function< void(const QString &) > commit)
    {
        close(false);
        multiline_ = multiline;
        commit_ = std::move(commit);
        text_->setPlainText(text);
        text_->selectAll();
        text_->setFixedHeight(QFontMetrics(text_->font()).lineSpacing() * (multiline ? 4 : 1) + 12);
        hint_->setStyleSheet("color: #667483;");
        hint_->setText(hint);
        setFixedWidth(multiline ? 270 : 230);
        hint_->setFixedWidth(width() - 14);
        hint_->setFixedHeight(hint_->heightForWidth(width() - 14));
        adjustSize();
        QPoint p = center - QPoint(width() / 2, height() / 2);
        p.setX(std::clamp(p.x(), 4, std::max(4, parentWidget()->width() - width() - 4)));
        p.setY(std::clamp(p.y(), 4, std::max(4, parentWidget()->height() - height() - 4)));
        move(p);
        show();
        raise();
        text_->setFocus();
    }

    // Returns false if the text was not valid and the editor stays open.
    bool close(bool save)
    {
        if (!commit_) return true;
        if (save)
        {
            auto commit = commit_;
            try
            {
                // disarm first: committing may move the focus
                commit_ = nullptr;
                commit(text_->toPlainText());
            }
            catch (const std::exception & e)
            {
                commit_ = commit;
                hint_->setStyleSheet("color: #b23a32;");
                hint_->setText(QString::fromUtf8(e.what()));
                hint_->setFixedHeight(hint_->heightForWidth(hint_->width()));
                adjustSize();
                return false;
            }
        }
        commit_ = nullptr;
        // Back to the canvas, unless the user has already gone elsewhere.
        if (text_->hasFocus()) parentWidget()->setFocus();
        hide();
        return true;
    }

protected:
    bool eventFilter(QObject * o, QEvent * e) override
    {
        if (e->type() == QEvent::KeyPress)
        {
            auto * k = static_cast< QKeyEvent * >(e);
            const bool enter = k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter;
            if (k->key() == Qt::Key_Escape) { close(false); return true; }
            if (enter && !(multiline_ && k->modifiers() & Qt::ShiftModifier)) { close(true); return true; }
        }
        if (e->type() == QEvent::FocusOut
            && static_cast< QFocusEvent * >(e)->reason() != Qt::PopupFocusReason
            && static_cast< QFocusEvent * >(e)->reason() != Qt::ActiveWindowFocusReason
            && !close(true))
            close(false);
        return QFrame::eventFilter(o, e);
    }

private:
    QPlainTextEdit * text_;
    QLabel * hint_;
    bool multiline_ = false;
    std::function< void(const QString &) > commit_;
};

//=============================================================================
// Canvas
//=============================================================================
Canvas::Canvas(Kind kind, QWidget * parent) : QGraphicsView(parent)
{
    machine_.kind = kind;
    setScene(new QGraphicsScene(this));
    scene()->setSceneRect(-20000, -20000, 40000, 40000);
    scene()->setItemIndexMethod(QGraphicsScene::NoIndex);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setFrameShape(QFrame::NoFrame);
    setDragMode(QGraphicsView::RubberBandDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setAcceptDrops(true);
    viewport()->setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);

    preview_ = new QGraphicsPathItem;
    preview_->setPen(QPen(theme::PRIMARY, 2, Qt::DashLine, Qt::RoundCap));
    preview_->setZValue(3);
    preview_->hide();
    scene()->addItem(preview_);

    editor_ = new InlineEditor(this);

    token_.setStartValue(0.0);
    token_.setEndValue(1.0);
    connect(&token_, &QVariantAnimation::valueChanged, this, [this](const QVariant & v)
    {
        for (const core::Fired & f : step_.fired)
            if (EdgeItem * e = edges_.value({f.from, f.to})) e->setToken(v.toReal());
    });
    connect(&token_, &QVariantAnimation::finished, this, &Canvas::applyStep);
}

void Canvas::setMachine(const core::Machine & m)
{
    editor_->close(false);
    machine_ = m;
    sync();
}

core::ArrowShapes Canvas::arrowShapes() const
{
    core::ArrowShapes shapes;
    for (const EdgeItem * e : edges_) shapes[{e->from, e->to}] = e->form;
    return shapes;
}

void Canvas::setMode(Mode mode)
{
    if (mode_ == mode) return;
    mode_ = mode;
    setDragMode(mode == SELECT ? QGraphicsView::RubberBandDrag : QGraphicsView::NoDrag);
    setHover(nullptr, false);
    emit modeChanged(mode);
}

// Bring the items in line with machine_, reusing the ones that still exist.
void Canvas::sync()
{
    for (auto it = edges_.begin(); it != edges_.end();)
        if (!machine_.edge(it.key().first, it.key().second)) { delete it.value(); it = edges_.erase(it); }
        else ++it;
    for (auto it = states_.begin(); it != states_.end();)
        if (!machine_.state(it.key()))
        {
            if (hover_ == it.value()) hover_ = nullptr;
            delete it.value();
            it = states_.erase(it);
        }
        else ++it;

    for (const core::State & s : machine_.states)
    {
        StateItem *& item = states_[s.id];
        if (!item) { item = new StateItem(s.id); scene()->addItem(item); }
        item->set(s, s.id == machine_.start);
    }
    for (const core::Edge & e : machine_.edges)
    {
        EdgeItem *& item = edges_[{e.from, e.to}];
        if (!item) { item = new EdgeItem(e.from, e.to); scene()->addItem(item); }
        item->setRules(machine_.kind, e.rules);
    }
    route();
    viewport()->update();
}

//-----------------------------------------------------------------------------
// Edge routing
//-----------------------------------------------------------------------------
void Canvas::route(int moved)
{
    // Loops go where there is room between the other arrows, and labels where
    // there is room between all of them, so the order matters.
    std::vector< EdgeItem * > todo;
    for (EdgeItem * e : std::as_const(edges_))
        if (moved < 0 || e->from == moved || e->to == moved) todo.push_back(e);
    for (EdgeItem * e : todo) if (e->from != e->to) routeEdge(e);
    for (EdgeItem * e : todo) if (e->from == e->to) routeLoop(e);
    for (EdgeItem * e : todo) e->setLabel(QRectF());
    for (EdgeItem * e : todo) placeLabel(e);
}

void Canvas::routeLoop(EdgeItem * item)
{
    const StateItem * s = states_[item->from];
    const qreal R = STATE_RADIUS;
    auto direction = [](int i) { return QPointF(std::cos(i * PI / 4), std::sin(i * PI / 4)); };
    // the loop leaves from the round end of the pill on its side
    auto base = [&](const QPointF & out)
    { return s->pos() + QPointF(std::abs(out.x()) < 0.1 ? 0 : std::copysign(s->half - R, out.x()), 0); };

    int best = 6;
    qreal best_cost = 1e9;
    for (int i : {6, 2, 5, 7, 0, 3, 1, 4})              // above first, then below, ...
    {
        const QPointF out = direction(i), middle = base(out) + out * (R + 28);
        qreal cost = i == 6 ? 0 : i == 2 ? 1 : 2;
        if (s->start && std::abs(i - 4) <= 1) cost += 30;
        // the label goes behind the loop
        const QSizeF size = item->label_size;
        const QPointF half(size.width() / 2, size.height() / 2);
        const qreal push = std::abs(out.x()) * half.x() + std::abs(out.y()) * half.y();
        const QRectF label(base(out) + out * (R + 42 + push) - half, size);
        for (const StateItem * t : std::as_const(states_))
            if (t != s && (t->outside(middle) < 36 || t->sceneBody().intersects(label))) cost += 20;
        for (const EdgeItem * e : std::as_const(edges_))
            if (e != item && e->from != e->to)
                for (const QPointF & p : e->points)
                    if (std::hypot(p.x() - middle.x(), p.y() - middle.y()) < 30) cost += 4;
        if (cost < best_cost) { best_cost = cost; best = i; }
    }
    const QPointF out = direction(best), side(-out.y(), out.x()), c = base(out);
    const qreal spread = 0.42;
    const QPointF p = c + (out * std::cos(spread) - side * std::sin(spread)) * (R + 1);
    const QPointF q = c + (out * std::cos(spread) + side * std::sin(spread)) * (R + 1);
    QPainterPath path(p);
    path.cubicTo(p + out * 50 - side * 22, q + out * 50 + side * 22, q);
    item->setCurve(path);
    item->form.loop = (360 - best * 45) % 360;             // y points down here
}

// Try a few places along the curve and keep the one that covers the least.
void Canvas::placeLabel(EdgeItem * item)
{
    const bool loop = item->from == item->to;
    const QPointF chord = item->points.back() - item->points.front();
    const QPointF sag = item->points[12] - (item->points.back() + item->points.front()) / 2;
    // outside of a bend; above a straight line
    int outer = chord.y() * sag.x() - chord.x() * sag.y() >= 0 ? 1 : -1;
    if (std::hypot(sag.x(), sag.y()) < 1) outer = chord.x() >= 0 ? 1 : -1;
    if (loop) outer = 1;

    QRectF best;
    qreal best_cost = 1e9;
    for (int i : {12, 9, 15, 7, 17, 5, 19})
        for (int side : {outer, -outer})
        {
            if (loop && (side != outer || i < 9 || i > 15)) continue;
            const QRectF r = item->labelAt(i, side), wide = r.adjusted(-2, -2, 2, 2);
            qreal cost = std::abs(i - 12) * 0.6 + (side == outer ? 0 : 3);
            for (const StateItem * s : std::as_const(states_))
                if (s->sceneBody().adjusted(-2, -2, 2, 2).intersects(r)) cost += 60;
            for (const EdgeItem * e : std::as_const(edges_))
            {
                if (e == item) continue;
                if (e->label.intersects(wide)) cost += 60;
                for (std::size_t k = 0; k + 1 < e->points.size(); ++k)
                    if (wide.contains(e->points[k]) || wide.contains((e->points[k] + e->points[k + 1]) / 2))
                        cost += 8;
            }
            if (cost >= best_cost) continue;
            best_cost = cost;
            best = r;
            item->form.label = i / 24.0;
            item->form.right = side < 0;
        }
    item->setLabel(best);
}

void Canvas::routeEdge(EdgeItem * item)
{
    const StateItem * a = states_[item->from], * b = states_[item->to];
    const QPointF A = a->pos(), B = b->pos(), d = unit(B - A), n(d.y(), -d.x());
    auto point = [&](qreal bend, qreal t)
    {
        const QPointF C = (A + B) / 2 + n * bend;
        return A * ((1 - t) * (1 - t)) + C * (2 * t * (1 - t)) + B * (t * t);
    };
    // Bend away from states that are in the way.  Two opposite edges bend to
    // different sides because n flips with the direction.
    auto blocked = [&](qreal bend)
    {
        for (const StateItem * s : std::as_const(states_))
        {
            if (s == a || s == b) continue;
            for (int i = 1; i < 16; ++i)
                if (s->outside(point(bend, i / 16.0)) < 8) return true;
        }
        return false;
    };
    const bool opposite = edges_.contains({item->to, item->from});
    qreal bend = opposite ? 38 : 0;
    for (qreal extra : {0.0, 70.0, -70.0, 120.0, -120.0, 180.0, -180.0, 260.0})
    {
        if (opposite && extra < 0) continue;
        if (!blocked(bend + extra)) { bend += extra; break; }
    }
    const QPointF chord = B - A;
    item->form.bend = std::atan2(2 * bend, std::max(1.0, std::hypot(chord.x(), chord.y()))) * 180 / PI;

    // cut the curve where it leaves a and enters b
    auto cut = [&](const StateItem * s, qreal in, qreal out, qreal gap)
    {
        for (int i = 0; i < 24; ++i)
        {
            const qreal mid = (in + out) / 2;
            (s->outside(point(bend, mid)) < gap ? in : out) = mid;
        }
        return out;
    };
    const qreal t0 = cut(a, 0, 0.5, 1), t1 = cut(b, 1, 0.5, 2);
    QPainterPath path(point(bend, t0));
    for (int i = 1; i <= 24; ++i) path.lineTo(point(bend, t0 + (t1 - t0) * i / 24));
    item->setCurve(path);
}

//-----------------------------------------------------------------------------
// Hit testing
//-----------------------------------------------------------------------------
StateItem * Canvas::stateAt(const QPoint & view_pos) const
{
    const QPointF p = mapToScene(view_pos);
    StateItem * best = nullptr;
    for (StateItem * s : states_)
        if (s->outside(p) < 4 && (!best || s->outside(p) < best->outside(p))) best = s;
    return best;
}

EdgeItem * Canvas::edgeAt(const QPoint & view_pos) const
{
    for (QGraphicsItem * i : items(view_pos))
        if (auto * e = qgraphicsitem_cast< EdgeItem * >(i)) return e;
    return nullptr;
}

bool Canvas::onRim(const StateItem * s, const QPoint & view_pos) const
{
    return s->outside(mapToScene(view_pos)) > -RIM;
}

QPoint Canvas::statePoint(int id, bool on_rim) const
{
    const StateItem * s = states_.value(id);
    return mapFromScene(s->pos() + QPointF(on_rim ? s->half - 3 : 0, 0));
}

QPoint Canvas::edgePoint(int from, int to) const
{
    return mapFromScene(edges_.value({from, to})->label.center());
}

void Canvas::setHover(StateItem * s, bool rim)
{
    if (hover_ && hover_ != s) hover_->setRimHover(false);
    hover_ = s;
    if (s) s->setRimHover(rim);
    viewport()->setCursor(rim ? Qt::CrossCursor : s ? Qt::OpenHandCursor : Qt::ArrowCursor);
}

//-----------------------------------------------------------------------------
// Mouse
//-----------------------------------------------------------------------------
void Canvas::mousePressEvent(QMouseEvent * e)
{
    const QPoint p = e->position().toPoint();
    if (e->button() == Qt::MiddleButton)
    {
        panning_ = true;
        pan_last_ = p;
        viewport()->setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (e->button() == Qt::LeftButton)
        if (StateItem * s = stateAt(p))
            if (mode_ == CONNECT || onRim(s, p))
            {
                setFocus();
                connect_from_ = s->id;
                connect_moved_ = false;
                connect_start_ = p;
                return;
            }
    if (e->button() == Qt::RightButton) return;         // see contextMenuEvent
    QGraphicsView::mousePressEvent(e);
}

void Canvas::mouseMoveEvent(QMouseEvent * e)
{
    const QPoint p = e->position().toPoint();
    if (panning_)
    {
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - (p.x() - pan_last_.x()));
        verticalScrollBar()->setValue(verticalScrollBar()->value() - (p.y() - pan_last_.y()));
        pan_last_ = p;
        return;
    }
    StateItem * over = stateAt(p);
    if (connect_from_ >= 0)
    {
        connect_moved_ = connect_moved_ || (p - connect_start_).manhattanLength() > 12;
        const StateItem * a = states_.value(connect_from_);
        setHover(over, over != nullptr);
        const QPointF end = mapToScene(p);
        QPainterPath path;
        if (connect_moved_ && over != a)
        {
            const QPointF d = unit(end - a->pos());
            path.moveTo(a->pos() + d * STATE_RADIUS);
            path.lineTo(end);
            path.addEllipse(end, 3, 3);
        }
        preview_->setPath(path);
        preview_->show();
        return;
    }
    QGraphicsView::mouseMoveEvent(e);
    if (e->buttons() & Qt::LeftButton)
    {
        for (QGraphicsItem * i : scene()->selectedItems())
            if (auto * s = qgraphicsitem_cast< StateItem * >(i)) route(s->id);
        return;
    }
    setHover(over, over && (mode_ == CONNECT || onRim(over, p)));
}

void Canvas::mouseReleaseEvent(QMouseEvent * e)
{
    if (panning_ && e->button() == Qt::MiddleButton)
    {
        panning_ = false;
        viewport()->setCursor(Qt::ArrowCursor);
        return;
    }
    if (connect_from_ >= 0 && e->button() == Qt::LeftButton)
    {
        finishConnect(e->position().toPoint());
        return;
    }
    QGraphicsView::mouseReleaseEvent(e);
    commitMoves();
}

void Canvas::finishConnect(const QPoint & view_pos)
{
    const int from = connect_from_;
    connect_from_ = -1;
    preview_->hide();
    setHover(nullptr, false);
    StateItem * target = stateAt(view_pos);
    if (!connect_moved_)
    {
        // a plain click: select the state, as anywhere else on it
        scene()->clearSelection();
        states_.value(from)->setSelected(true);
        return;
    }
    if (!target)
    {
        const QPointF p = mapToScene(view_pos);
        const int id = machine_.add_state(p.x(), p.y());
        sync();
        emit changed(tr("Add state"));
        editEdge(from, id);
        return;
    }
    editEdge(from, target->id);
}

void Canvas::commitMoves()
{
    bool moved = false;
    for (core::State & s : machine_.states)
    {
        const QPointF p = states_[s.id]->pos();
        if (p == QPointF(s.x, s.y)) continue;
        s.x = p.x();
        s.y = p.y();
        moved = true;
    }
    if (!moved) return;
    route();
    emit changed(tr("Move"));
}

void Canvas::mouseDoubleClickEvent(QMouseEvent * e)
{
    if (e->button() != Qt::LeftButton) return;
    const QPoint p = e->position().toPoint();
    if (const StateItem * s = stateAt(p)) renameState(s->id);
    else if (const EdgeItem * edge = edgeAt(p)) editEdge(edge->from, edge->to);
    else addState(mapToScene(p), false);
}

void Canvas::contextMenuEvent(QContextMenuEvent * e)
{
    QMenu menu(this);
    if (StateItem * s = stateAt(e->pos()))
    {
        const int id = s->id;
        menu.addAction(tr("Set as start state"), this, [=]
        {
            machine_.start = id;
            sync();
            emit changed(tr("Set start state"));
        })->setEnabled(id != machine_.start);
        menu.addAction(s->accepting ? tr("Make non-accepting") : tr("Make accepting"), this, [=]
        {
            machine_.state(id)->accepting = !machine_.state(id)->accepting;
            sync();
            emit changed(tr("Change accepting state"));
        });
        menu.addAction(tr("Rename..."), this, [=] { renameState(id); });
        menu.addAction(tr("Add self-loop..."), this, [=] { editEdge(id, id); });
        menu.addSeparator();
        menu.addAction(tr("Delete state"), this, [=]
        {
            machine_.remove_state(id);
            sync();
            emit changed(tr("Delete state"));
        });
    }
    else if (EdgeItem * edge = edgeAt(e->pos()))
    {
        const int from = edge->from, to = edge->to;
        menu.addAction(tr("Edit moves..."), this, [=] { editEdge(from, to); });
        menu.addAction(tr("Delete arrow"), this, [=]
        {
            machine_.remove_edge(from, to);
            sync();
            emit changed(tr("Delete arrow"));
        });
    }
    else
    {
        const QPointF p = mapToScene(e->pos());
        menu.addAction(tr("Add state here"), this, [=] { addState(p, false); });
        menu.addAction(tr("Add accepting state here"), this, [=] { addState(p, true); });
        menu.addSeparator();
        menu.addAction(tr("Fit to window"), this, &Canvas::fit);
    }
    menu.exec(e->globalPos());
}

void Canvas::wheelEvent(QWheelEvent * e)
{
    if (e->modifiers() & Qt::ControlModifier) zoom(std::pow(1.0015, e->angleDelta().y()));
    else QGraphicsView::wheelEvent(e);                  // scrolls
}

void Canvas::keyPressEvent(QKeyEvent * e)
{
    if (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) deleteSelection();
    else if (e->key() == Qt::Key_Escape) { scene()->clearSelection(); setMode(SELECT); }
    else if (e->key() == Qt::Key_F2)
    {
        for (QGraphicsItem * i : scene()->selectedItems())
        {
            if (auto * s = qgraphicsitem_cast< StateItem * >(i)) { renameState(s->id); return; }
            if (auto * t = qgraphicsitem_cast< EdgeItem * >(i)) { editEdge(t->from, t->to); return; }
        }
    }
    else if (e->matches(QKeySequence::SelectAll))
        for (StateItem * s : std::as_const(states_)) s->setSelected(true);
    else QGraphicsView::keyPressEvent(e);
}

//-----------------------------------------------------------------------------
// Drag and drop from the toolbar
//-----------------------------------------------------------------------------
void Canvas::dragEnterEvent(QDragEnterEvent * e)
{
    if (e->mimeData()->hasFormat(MIME)) e->acceptProposedAction();
}

void Canvas::dragMoveEvent(QDragMoveEvent * e)
{
    if (e->mimeData()->hasFormat(MIME)) e->acceptProposedAction();
}

void Canvas::dropEvent(QDropEvent * e)
{
    if (!e->mimeData()->hasFormat(MIME)) return;
    addState(mapToScene(e->position().toPoint()), e->mimeData()->data(MIME) == "accepting");
    e->acceptProposedAction();
    setFocus();
}

//-----------------------------------------------------------------------------
// Editing
//-----------------------------------------------------------------------------
void Canvas::addState(const QPointF & p, bool accepting)
{
    const int id = machine_.add_state(p.x(), p.y(), accepting);
    sync();
    scene()->clearSelection();
    states_[id]->setSelected(true);
    emit changed(tr("Add state"));
}

void Canvas::addStateInView(bool accepting)
{
    // the first free spot, going outwards from the middle of the view
    const QPointF c = mapToScene(viewport()->rect().center());
    for (int i = 0;; ++i)
    {
        const qreal angle = i * 2.4, r = 45 * std::sqrt(qreal(i));
        const QPointF p = c + QPointF(r * std::cos(angle), r * std::sin(angle));
        bool free = true;
        for (const StateItem * s : std::as_const(states_)) free = free && s->outside(p) > STATE_RADIUS + 20;
        if (free) { addState(p, accepting); return; }
    }
}

void Canvas::deleteSelection()
{
    const auto selected = scene()->selectedItems();
    if (selected.isEmpty()) return;
    std::vector< int > states;
    std::vector< EdgeKey > edges;
    for (QGraphicsItem * i : selected)
    {
        if (auto * s = qgraphicsitem_cast< StateItem * >(i)) states.push_back(s->id);
        if (auto * t = qgraphicsitem_cast< EdgeItem * >(i)) edges.push_back({t->from, t->to});
    }
    for (int id : states) machine_.remove_state(id);
    for (const EdgeKey & k : edges) machine_.remove_edge(k.first, k.second);
    sync();
    emit changed(tr("Delete"));
}

void Canvas::openEditor(const QPointF & scene_pos, const QString & text, const QString & hint,
                        bool multiline, std::function< void(const QString &) > commit)
{
    editor_->open(mapFromScene(scene_pos), text, hint, multiline, std::move(commit));
}

void Canvas::editEdge(int from, int to)
{
    const core::Edge * e = machine_.edge(from, to);
    const QString old = e ? QString::fromStdString(core::rules_text(machine_.kind, e->rules)) : QString();
    QString hint;
    switch (machine_.kind)
    {
        case Kind::DFA: hint = tr("Symbols, e.g.  a, b  or  0..9\nEnter saves, Esc cancels"); break;
        case Kind::NFA: hint = tr("Symbols, e.g.  a, b  or  0..9.  Leave blank or type ~ or eps for ε (read nothing).\nEnter saves, Esc cancels"); break;
        case Kind::PDA: hint = tr("read, pop -> push   e.g.  a, X -> YX\n"
                                  "~ or eps is ε (nothing), 0..9 is every digit.\n"
                                  "Shift+Enter for another move."); break;
        case Kind::TM:  hint = tr("read -> write, L, R or N (stay)   e.g.  0 -> X, R\n"
                                  "Type 0..9 for every digit. Blank is %1.\n"
                                  "Shift+Enter for another move.")
                                   .arg(QString::fromStdString(machine_.blank)); break;
    }
    const EdgeItem * item = edges_.value({from, to});
    const QPointF at = item ? item->label.center()
                       : from == to ? states_[from]->pos() - QPointF(0, STATE_RADIUS + 50)
                                    : (states_[from]->pos() + states_[to]->pos()) / 2;
    const bool multiline = machine_.kind == Kind::PDA || machine_.kind == Kind::TM;
    openEditor(at, old, hint, multiline, [=](const QString & text)
    {
        if (!machine_.state(from) || !machine_.state(to)) return;
        const auto rules = core::parse_rules(machine_, text.toStdString());
        core::Edge * edge = machine_.edge(from, to);
        if (edge && edge->rules == rules) return;
        if (edge) edge->rules = rules;
        else machine_.edges.push_back({from, to, rules});
        sync();
        emit changed(tr("Edit moves"));
    });
}

void Canvas::renameState(int id)
{
    openEditor(states_[id]->pos(), QString::fromStdString(machine_.state(id)->name),
               tr("State name. Enter saves, Esc cancels."), false, [=](const QString & text)
    {
        core::State * s = machine_.state(id);
        const std::string name = text.trimmed().toStdString();
        if (!s || name == s->name) return;
        if (name.empty()) throw std::invalid_argument("A state needs a name.");
        if (machine_.state_named(name)) throw std::invalid_argument(name + " is already taken.");
        s->name = name;
        sync();
        emit changed(tr("Rename state"));
    });
}

//-----------------------------------------------------------------------------
// Running
//-----------------------------------------------------------------------------
void Canvas::showStep(const core::Step & step, int msec, const core::Verdict * verdict, const Route & route)
{
    token_.stop();
    for (EdgeItem * e : std::as_const(edges_)) { e->setToken(-1); e->setFired({}); }
    step_ = step;
    route_ = route;
    has_verdict_ = verdict != nullptr;
    if (verdict) verdict_ = *verdict;
    std::map< EdgeKey, std::set< int > > used;
    for (const auto * moves : {&route_.moves, &step_.fired})
        for (const core::Fired & f : *moves) used[{f.from, f.to}].insert(f.rule);
    for (const auto & u : used)
        if (EdgeItem * e = edges_.value(u.first)) e->setFired(u.second);
    if (msec > 0 && !step_.fired.empty())
    {
        token_.setDuration(msec);
        token_.start();
    }
    else applyStep();
}

void Canvas::applyStep()
{
    for (EdgeItem * e : std::as_const(edges_)) e->setToken(-1);
    for (StateItem * s : std::as_const(states_)) s->setLook(StateItem::PLAIN);
    for (int id : route_.states)
        if (StateItem * s = states_.value(id)) s->setLook(StateItem::VISITED);
    for (int id : step_.waiting)
        if (StateItem * s = states_.value(id)) s->setLook(StateItem::WAITING);
    for (int id : step_.active)
    {
        StateItem * s = states_.value(id);
        if (!s) continue;
        bool good = s->accepting || (machine_.kind == Kind::PDA && machine_.empty_stack);
        if (!step_.branches.empty())            // several branches can be in this state
            good = std::any_of(step_.branches.begin(), step_.branches.end(), [&](const core::Branch & b)
                               { return b.state == id && b.end == core::Branch::ACCEPTS; });
        StateItem::Look look = StateItem::ACTIVE;
        if (has_verdict_ && verdict_ == core::Verdict::REJECTED) look = StateItem::BAD;
        if (has_verdict_ && verdict_ == core::Verdict::ACCEPTED && good) look = StateItem::GOOD;
        s->setLook(look);
    }
}

void Canvas::clearStep()
{
    showStep(core::Step(), 0);
}

//-----------------------------------------------------------------------------
// View
//-----------------------------------------------------------------------------
void Canvas::fit()
{
    if (!isVisible()) { fit_pending_ = true; return; }
    fit_pending_ = false;
    QRectF r;
    for (const StateItem * s : std::as_const(states_)) r |= s->sceneBoundingRect();
    for (const EdgeItem * e : std::as_const(edges_)) r |= e->sceneBoundingRect();
    if (r.isEmpty()) r = QRectF(-200, -150, 400, 300);
    const qreal f = std::min((viewport()->width() - 40) / r.width(), (viewport()->height() - 40) / r.height());
    resetTransform();
    scale(std::clamp(f, 0.3, 1.25), std::clamp(f, 0.3, 1.25));
    centerOn(r.center());
}

void Canvas::zoom(qreal factor)
{
    const qreal now = transform().m11(), next = std::clamp(now * factor, 0.2, 3.0);
    scale(next / now, next / now);
}

void Canvas::showEvent(QShowEvent * e)
{
    QGraphicsView::showEvent(e);
    if (fit_pending_) QMetaObject::invokeMethod(this, &Canvas::fit, Qt::QueuedConnection);
}

void Canvas::resizeEvent(QResizeEvent * e)
{
    // keep the middle of the picture in the middle
    const QPointF c = mapToScene(QRect(QPoint(0, 0), e->oldSize()).center());
    QGraphicsView::resizeEvent(e);
    if (e->oldSize().isValid()) centerOn(c);
}

void Canvas::drawBackground(QPainter * p, const QRectF & r)
{
    p->fillRect(r, theme::PAPER);
    if (transform().m11() < 0.5) return;
    p->setPen(QPen(theme::BORDER, 1.6, Qt::SolidLine, Qt::RoundCap));
    const int g = 30;
    QVector< QPointF > dots;
    for (qreal x = std::floor(r.left() / g) * g; x < r.right(); x += g)
        for (qreal y = std::floor(r.top() / g) * g; y < r.bottom(); y += g) dots << QPointF(x, y);
    p->drawPoints(dots.constData(), int(dots.size()));
}

void Canvas::drawForeground(QPainter * p, const QRectF &)
{
    if (!machine_.states.empty()) return;
    p->save();
    p->resetTransform();
    p->setPen(theme::MUTED);
    QFont f = font();
    f.setPointSizeF(f.pointSizeF() + 3);
    p->setFont(f);
    p->drawText(viewport()->rect(), Qt::AlignCenter,
                tr("Drag a state here from the toolbar,\nor double-click to add one"));
    p->restore();
}
