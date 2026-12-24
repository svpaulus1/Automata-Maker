#include "steptable.h"
#include "theme.h"

#include <QHeaderView>
#include <QItemSelectionModel>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTableWidget>

#include <algorithm>

namespace
{
    const int MAX_COLUMN = 100;
    const int MAX_DETAIL = 100;                 // rows shown in full at once
}

StepTable::StepTable(const QStringList & columns, int wide, QWidget * parent) : QSplitter(Qt::Vertical, parent)
{
    table_ = new QTableWidget(0, int(columns.size()));
    table_->setHorizontalHeaderLabels(columns);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);       // showStep() selects
    table_->setShowGrid(false);
    table_->setWordWrap(false);
    table_->verticalHeader()->hide();
    table_->verticalHeader()->setDefaultSectionSize(26);
    table_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table_->horizontalHeader()->setDefaultSectionSize(62);
    if (wide < 0) table_->horizontalHeader()->setStretchLastSection(true);
    else
    {
        table_->horizontalHeader()->setSectionResizeMode(wide, QHeaderView::Stretch);
        table_->horizontalHeader()->setSectionResizeMode(int(columns.size()) - 1, QHeaderView::ResizeToContents);
    }

    detail_ = new QPlainTextEdit;
    detail_->setObjectName("detail");
    detail_->setReadOnly(true);
    detail_->setPlaceholderText(tr("Click a row to see all of its text."));
    detail_->setMinimumHeight(60);

    addWidget(table_);
    addWidget(detail_);
    setStretchFactor(0, 1);
    setStretchFactor(1, 0);
    setSizes({400, 90});
    setChildrenCollapsible(false);

    // keep the step in view when the table gets smaller
    connect(table_->verticalScrollBar(), &QScrollBar::rangeChanged, this, &StepTable::scrollToStep,
            Qt::QueuedConnection);
    connect(table_, &QTableWidget::cellClicked, this, [this](int row)
    {
        emit stepClicked(steps_[row]);
        showStep(steps_[row]);
        detail_->setPlainText(rowText(row, 0, "\n"));
    });
}

void StepTable::setRows(const QList< QStringList > & rows, const QList< int > & steps)
{
    steps_ = steps;
    if (steps_.isEmpty())
        for (int i = 0; i < rows.size(); ++i) steps_ << i;

    table_->setRowCount(int(rows.size()));
    for (int r = 0; r < rows.size(); ++r)
        for (int c = 0; c < rows[r].size(); ++c)
        {
            const QString & text = rows[r][c];
            auto * item = new QTableWidgetItem(text);
            // rich text is wrapped, plain text is not
            item->setToolTip(text.size() > 60 ? "<p>" + text.toHtmlEscaped() + "</p>" : text);
            table_->setItem(r, c, item);
        }
    for (int c = 0; c + 1 < table_->columnCount(); ++c)
    {
        table_->resizeColumnToContents(c);
        table_->setColumnWidth(c, std::min(table_->columnWidth(c) + 6, MAX_COLUMN));
    }
    detail_->clear();
}

void StepTable::showStep(int step)
{
    const int first = int(std::lower_bound(steps_.begin(), steps_.end(), step) - steps_.begin());
    const int last = int(std::upper_bound(steps_.begin(), steps_.end(), step) - steps_.begin()) - 1;
    if (first > last) return;

    const QAbstractItemModel * m = table_->model();
    table_->selectionModel()->select(QItemSelection(m->index(first, 0), m->index(last, m->columnCount() - 1)),
                                     QItemSelectionModel::ClearAndSelect);
    scrollToStep();

    if (first == last) { detail_->setPlainText(rowText(first, 0, "\n")); return; }
    QStringList lines;                          // without the number of the step
    for (int r = first; r <= last && lines.size() < MAX_DETAIL; ++r) lines << rowText(r, 1, ",  ");
    if (last - first >= MAX_DETAIL) lines << "...";
    detail_->setPlainText(lines.join("\n"));
}

void StepTable::scrollToStep()
{
    const QItemSelection rows = table_->selectionModel()->selection();
    if (rows.isEmpty()) return;
    table_->scrollTo(table_->model()->index(rows.first().bottom(), 0));
    table_->scrollTo(table_->model()->index(rows.first().top(), 0));
}

QString StepTable::detail() const { return detail_->toPlainText(); }

QString StepTable::rowText(int row, int first_column, const QString & separator) const
{
    QStringList parts;
    for (int c = first_column; c < table_->columnCount(); ++c)
        if (!table_->item(row, c)->text().isEmpty())
            parts << table_->horizontalHeaderItem(c)->text() + ": " + table_->item(row, c)->text();
    return parts.join(separator);
}
