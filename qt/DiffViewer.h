#pragma once

#include <QPlainTextEdit>
#include <QStringList>

namespace qualification {

// Compare corresponding lines in bounded time even for large failure logs.
class DiffViewer final : public QPlainTextEdit {
public:
    DiffViewer()
    {
        setReadOnly(true);
        setPlaceholderText(tr("Select a later attempt to compare output."));
    }

    void compare(const QString &expected, const QString &actual)
    {
        auto left = expected.split('\n');
        auto right = actual.split('\n');
        QStringList changes;
        for (int index = 0; index < qMax(left.size(), right.size()); ++index) {
            if (index < left.size() && index < right.size() && left[index] == right[index])
                continue;
            changes << tr("Line %1").arg(index + 1);
            if (index < left.size())
                changes << "- " + left[index];
            if (index < right.size())
                changes << "+ " + right[index];
        }
        setPlainText(changes.isEmpty() ? tr("Identical output") : changes.join("\n"));
    }
};

} // namespace qualification
