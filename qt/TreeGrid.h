#pragma once

#include <QHeaderView>
#include <QTreeWidget>

namespace qualification {

class TreeGrid final : public QTreeWidget {
public:
    TreeGrid()
    {
        setUniformRowHeights(true);
        setAlternatingRowColors(true);
        setSelectionMode(ExtendedSelection);
        setEditTriggers(NoEditTriggers);
        header()->setStretchLastSection(false);
    }

    void resetGroups()
    {
        groups.clear();
        clear();
    }

    QTreeWidgetItem *addRow(const QString &group, const QStringList &fields, const QString &key,
                            const QString &source)
    {
        auto &parent = groups[group];
        if (!parent) {
            parent = new QTreeWidgetItem(this, QStringList{group});
            parent->setFlags(Qt::ItemIsEnabled);
            parent->setExpanded(true);
            parent->setFirstColumnSpanned(true);
            parent->setForeground(0, QColor("#84baff"));
        }
        auto item = new QTreeWidgetItem(parent, fields);
        item->setData(0, Qt::UserRole, key);
        item->setToolTip(0, key + "\n" + source);
        return item;
    }

    void filter(const QString &query)
    {
        for (auto group : groups) {
            bool visible = false;
            for (int index = 0; index < group->childCount(); ++index) {
                auto item = group->child(index);
                bool matches = item->toolTip(0).contains(query, Qt::CaseInsensitive);
                item->setHidden(!matches);
                visible |= matches;
            }
            group->setHidden(!visible);
        }
    }

    QStringList selectedKeys() const
    {
        QStringList keys;
        for (auto item : selectedItems())
            if (item->parent() && !item->isHidden() && item->parent()->isExpanded())
                keys.append(item->data(0, Qt::UserRole).toString());
        return keys;
    }

private:
    QHash<QString, QTreeWidgetItem *> groups;
};

} // namespace qualification
