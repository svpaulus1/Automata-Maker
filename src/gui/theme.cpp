#include "theme.h"

#include <QFontDatabase>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QStyleFactory>

namespace theme
{
QIcon icon(Icon which)
{
    auto draw = [&](const QColor & c)
    {
        QPixmap pm(40, 40);                     // drawn on a 20 x 20 grid
        pm.setDevicePixelRatio(2);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        auto triangle = [&](qreal x, qreal w, bool right)
        {
            QPainterPath t;
            t.moveTo(right ? x : x + w, 4);
            t.lineTo(right ? x + w : x, 10);
            t.lineTo(right ? x : x + w, 16);
            t.closeSubpath();
            p.drawPath(t);
        };
        auto bar = [&](qreal x, qreal w) { p.drawRoundedRect(QRectF(x, 4, w, 12), 1, 1); };
        switch (which)
        {
            case Icon::PLAY:  triangle(5, 11, true); break;
            case Icon::PAUSE: bar(5, 3.5); bar(11.5, 3.5); break;
            case Icon::NEXT:  bar(4, 2.5); triangle(8, 8, true); break;
            case Icon::BACK:  triangle(4, 8, false); bar(13.5, 2.5); break;
            case Icon::FIRST: bar(2.5, 2.5); triangle(5, 6.5, false); triangle(11.5, 6.5, false); break;
            case Icon::LAST:  triangle(2, 6.5, true); triangle(8.5, 6.5, true); bar(15, 2.5); break;
        }
        return pm;
    };
    QIcon i(draw(INK));
    i.addPixmap(draw(FAINT), QIcon::Disabled);
    return i;
}

QFont mono(int points)
{
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setPointSize(points);
    return f;
}

void apply(QApplication & app)
{
    // One look on every platform, light regardless of the system setting.
    app.setStyle(QStyleFactory::create("Fusion"));
    app.setWindowIcon(QIcon(":/automata-maker.ico"));
    QPalette p;
    p.setColor(QPalette::Window, PANEL);
    p.setColor(QPalette::WindowText, INK);
    p.setColor(QPalette::Base, PAPER);
    p.setColor(QPalette::AlternateBase, PANEL);
    p.setColor(QPalette::Text, INK);
    p.setColor(QPalette::PlaceholderText, FAINT);
    p.setColor(QPalette::Button, PAPER);
    p.setColor(QPalette::ButtonText, INK);
    p.setColor(QPalette::ToolTipBase, INK);
    p.setColor(QPalette::ToolTipText, PAPER);
    p.setColor(QPalette::Highlight, PRIMARY);
    p.setColor(QPalette::HighlightedText, PAPER);
    p.setColor(QPalette::Link, PRIMARY);
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, FAINT);
    app.setPalette(p);

    app.setStyleSheet(R"(
        QTabWidget::pane { border: none; border-top: 1px solid #d3d9e0; }
        QTabBar::tab { padding: 8px 16px; border: none; border-bottom: 3px solid transparent;
                       color: #667483; background: transparent; }
        QTabBar::tab:hover { color: #1c2733; }
        QTabBar::tab:selected { color: #1f6f8b; border-bottom-color: #1f6f8b; }
        #modes > QTabBar::tab { padding: 10px 20px; font-weight: 600; }
        QPushButton, QToolButton { padding: 5px 10px; border: 1px solid #d3d9e0; border-radius: 6px;
                                   background: #ffffff; }
        QToolButton#symbols { padding: 3px 10px; }
        QTabBar::scroller { width: 48px; }
        QTabBar QToolButton { padding: 0; border: none; border-radius: 4px; background: #f3f5f8; }
        QTabBar QToolButton:hover { background: #d9ebf1; }
        QToolButton#small { padding: 1px 7px; }
        QPushButton:hover, QToolButton:hover { border-color: #1f6f8b; }
        QPushButton:pressed, QToolButton:pressed, QToolButton:checked
            { background: #d9ebf1; border-color: #1f6f8b; }
        QPushButton:disabled, QToolButton:disabled { background: #f3f5f8; }
        QPushButton:focus, QToolButton:focus { border-color: #1f6f8b; }
        QPushButton#primary { background: #1f6f8b; color: #ffffff; border-color: #1f6f8b;
                              font-weight: 600; padding: 5px 18px; }
        QPushButton#primary:hover { background: #195d75; }
        QLineEdit, QPlainTextEdit, QTextBrowser, QTableWidget
            { border: 1px solid #d3d9e0; border-radius: 6px; background: #ffffff; }
        QLineEdit { padding: 5px 8px; }
        QLineEdit:focus, QPlainTextEdit:focus { border-color: #1f6f8b; }
        QHeaderView::section { background: #f3f5f8; color: #667483; border: none;
                               border-bottom: 1px solid #d3d9e0; padding: 5px 7px; }
        QTableWidget::item { border: none; padding: 0 5px; }
        QTableWidget::item:selected { background: #d9ebf1; color: #1c2733; }
        QPlainTextEdit#detail { background: #f3f5f8; }
        QToolTip { color: #ffffff; background: #1c2733; border: 1px solid #1c2733; padding: 3px; }
        QSplitter::handle { background: transparent; }
        QScrollBar#tape { background: #e6eaef; border: none; border-radius: 5px; height: 10px; }
        QScrollBar#tape::handle { background: #9aa7b4; border-radius: 5px; min-width: 40px; }
        QScrollBar#tape::handle:hover { background: #1f6f8b; }
        QScrollBar#tape::add-line, QScrollBar#tape::sub-line { width: 0; }
        QScrollBar#tape::add-page, QScrollBar#tape::sub-page { background: transparent; }
        QLabel#heading { color: #667483; font-weight: 600; }
        QLabel#hint { color: #667483; }
    )");
}
}
