#include "documenttab.h"

#include <QLayout>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QTabBar>
#include <QTabWidget>

#include <algorithm>

QPlainTextEdit * DocumentTab::newDescriptionBox()
{
    auto * box = new QPlainTextEdit;
    box->setObjectName("description");
    box->setPlaceholderText(tr("What is this meant to do? Write it down here; it is saved with the file."));
    box->setTabChangesFocus(true);
    return box;
}

void DocumentTab::makeRoomForTabs(QTabWidget * tabs)
{
    QWidget * part = tabs;
    while (part && !qobject_cast< QSplitter * >(part->parentWidget())) part = part->parentWidget();
    auto * split = part ? static_cast< QSplitter * >(part->parentWidget()) : nullptr;
    const int i = split ? split->indexOf(part) : 0;
    if (i < 1) return;
    const QMargins m = part->layout() ? part->layout()->contentsMargins() : QMargins();
    QList< int > sizes = split->sizes();
    const int more = std::min(tabs->tabBar()->sizeHint().width() + m.left() + m.right() - sizes[i], sizes[i - 1] - 300);
    if (more <= 0) return;
    sizes[i] += more;
    sizes[i - 1] -= more;
    split->setSizes(sizes);
}
