#pragma once

#include <QAbstractTableModel>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QTableWidget>

namespace qualification {

inline QColor tone(const QString &outcome)
{
    static const QHash<QString, QColor> colors{
        {"passed", "#46d5ab"}, {"failed", "#ff7885"}, {"blocked", "#f8b95f"},
        {"timeout", "#cc9aff"}, {"skipped", "#8c9bb0"}, {"unknown", "#a9bad2"}
    };
    return colors.value(outcome, QColor("#6caaff"));
}

// Store only observed combinations. The list retains every run and its evidence.
class ResultMatrix final : public QAbstractTableModel {
public:
    explicit ResultMatrix(QTableWidget *list) : QAbstractTableModel(list), results(list) {}

    void rebuild()
    {
        beginResetModel();
        targets.clear();
        tests.clear();
        cells.clear();
        positions.clear();
        QHash<QString, int> rows;
        QHash<QString, int> columns;
        for (int index = 0; index < results->rowCount(); ++index) {
            if (results->isRowHidden(index))
                continue;
            const QString test = results->item(index, 0)->text();
            const QString target = results->item(index, 1)->text();
            if (!rows.contains(target)) {
                rows.insert(target, targets.size());
                targets.append(target);
            }
            if (!columns.contains(test)) {
                columns.insert(test, tests.size());
                tests.append(test);
            }
            const auto position = qMakePair(rows.value(target), columns.value(test));
            cells[position].append(index);
            positions.insert(index, position);
        }
        endResetModel();
    }

    int rowCount(const QModelIndex & = {}) const override { return targets.size(); }
    int columnCount(const QModelIndex & = {}) const override { return tests.size(); }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (role != Qt::DisplayRole && role != Qt::ToolTipRole)
            return {};
        if (orientation == Qt::Vertical)
            return targets.value(section);
        if (role == Qt::DisplayRole && tests.size() > 6)
            return QString::number(section + 1);
        return tests.value(section);
    }

    QModelIndex position(int row) const
    {
        if (!positions.contains(row))
            return {};
        const auto cell = positions.value(row);
        return index(cell.first, cell.second);
    }

    QList<int> runs(const QModelIndex &index) const
    {
        return cells.value({index.row(), index.column()});
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        const auto matches = runs(index);
        if (matches.isEmpty())
            return {};
        const auto outcome = results->item(matches.last(), 2)->text();
        if (role == Qt::DisplayRole)
            return outcome;
        if (role == Qt::ToolTipRole || role == Qt::AccessibleTextRole)
            return tr("%1  /  %2\n%3  ·  %4 results")
                .arg(targets.at(index.row()), tests.at(index.column()), outcome).arg(matches.size());
        return {};
    }

private:
    QTableWidget *results;
    QStringList targets;
    QStringList tests;
    QHash<QPair<int, int>, QList<int>> cells;
    QHash<int, QPair<int, int>> positions;
};

class CellPainter final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const auto outcome = index.data().toString();
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const bool hover = option.state.testFlag(QStyle::State_MouseOver);
        const bool compact = option.rect.width() < 94;
        const auto color = tone(outcome);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const int gap = compact ? 2 : 5;
        const QRect box = option.rect.adjusted(gap, 6, -gap, -6);
        painter->setPen(Qt::NoPen);
        if (outcome.isEmpty()) {
            painter->setBrush(QColor("#354152"));
            painter->drawRoundedRect(QRect(box.center() - QPoint(4, 1), QSize(9, 2)), 1, 1);
        } else {
            QColor fill = color;
            const bool passed = outcome == "passed";
            if (!compact || passed)
                fill.setAlpha(hover ? 86 : 40);
            painter->setBrush(fill);
            painter->drawRoundedRect(box, 5, 5);
            painter->setPen(compact ? QColor("#101723") : color);
            QFont font = option.font;
            font.setWeight(QFont::DemiBold);
            painter->setFont(font);
            QString text = outcome;
            text[0] = text.at(0).toUpper();
            if (compact)
                text = text.left(1);
            if (compact && passed) {
                painter->setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                const QPoint center = box.center();
                painter->drawPolyline(QPolygon{center + QPoint(-4, 0), center + QPoint(-1, 3),
                                               center + QPoint(5, -3)});
            } else {
                painter->drawText(box, Qt::AlignCenter, text);
            }
        }
        if (selected || hover) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(QColor(selected ? "#e3efff" : "#738ca9"), 1.5));
            painter->drawRoundedRect(box.adjusted(-1, -1, 1, 1), 6, 6);
        }
        painter->restore();
    }
};

} // namespace qualification
