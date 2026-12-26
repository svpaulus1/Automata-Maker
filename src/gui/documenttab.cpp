#include "documenttab.h"

#include <QPlainTextEdit>

QPlainTextEdit * DocumentTab::newDescriptionBox()
{
    auto * box = new QPlainTextEdit;
    box->setObjectName("description");
    box->setPlaceholderText(tr("What is this meant to do? Write it down here; it is saved with the file."));
    box->setTabChangesFocus(true);
    return box;
}
