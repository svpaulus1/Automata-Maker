//=============================================================================
// documenttab.h -- what the main window needs to know about a tab
//=============================================================================
#ifndef GUI_DOCUMENTTAB_H
#define GUI_DOCUMENTTAB_H

#include "bridge.h"
#include "runbar.h"

#include <QJsonObject>
#include <QWidget>

class QPlainTextEdit;

class DocumentTab : public QWidget
{
    Q_OBJECT

public:
    using QWidget::QWidget;

    virtual QString typeName() const = 0;       // "dfa", ..., as used in files
    virtual RunBar * runBar() const = 0;

    virtual void newDocument() = 0;
    virtual QJsonObject save() const = 0;
    virtual void load(const QJsonObject & o) = 0;       // throws std::runtime_error

    virtual QStringList exampleTitles() const = 0;
    virtual void loadExample(int i) = 0;

    virtual void undo() = 0;
    virtual void redo() = 0;
    virtual bool isModified() const = 0;
    virtual void setSaved() = 0;

    QString path;                               // file, empty if never saved

protected:
    // The box on the Description page, where users explain what they made.
    static QPlainTextEdit * newDescriptionBox();
    // Widen the part of the window with these tabs until all of them fit, if
    // the part on its left is large enough.
    static void makeRoomForTabs(class QTabWidget * tabs);

signals:
    void modifiedChanged();
    // The results of the conversion buttons; the main window opens them in
    // the tab they belong to.
    void machineProduced(const core::Machine & m, const QString & input, const QString & report);
    void regexProduced(const QString & regex, const QString & input, const QString & description);
    void grammarProduced(const QString & grammar, const QString & input, const QString & description,
                         const QString & report);
};

#endif
