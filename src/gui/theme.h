//=============================================================================
// theme.h -- colours, fonts, icons and the application style sheet
//=============================================================================
#ifndef GUI_THEME_H
#define GUI_THEME_H

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QIcon>

namespace theme
{
    const QColor INK("#1c2733");
    const QColor MUTED("#667483");
    const QColor FAINT("#a3adb8");
    const QColor BORDER("#d3d9e0");
    const QColor PANEL("#f3f5f8");
    const QColor PAPER("#ffffff");
    const QColor PRIMARY("#1f6f8b");
    const QColor PRIMARY_SOFT("#d9ebf1");
    const QColor ACTIVE("#ffc24a");             // current state, current symbol
    const QColor ACTIVE_INK("#8a5a00");
    const QColor WAITING("#fff0cf");            // a state whose turn is still to come
    const QColor GOOD("#23794a");
    const QColor GOOD_SOFT("#bfe6cd");
    const QColor BAD("#b23a32");
    const QColor BAD_SOFT("#f6cbc7");

    enum class Icon { PLAY, PAUSE, NEXT, BACK, FIRST, LAST };
    QIcon icon(Icon which);

    QFont mono(int points = 10);
    void apply(QApplication & app);
}

#endif
