#pragma once

#include <QLineEdit>
#include <QPlainTextEdit>
#include <QVBoxLayout>

namespace qualification {

class LogViewer final : public QWidget {
public:
    LogViewer()
    {
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        auto search = new QLineEdit;
        search->setPlaceholderText(tr("Find in output · Enter for next"));
        search->setClearButtonEnabled(true);
        layout->addWidget(search);
        output = new QPlainTextEdit;
        output->setObjectName("attempt-output");
        output->setReadOnly(true);
        output->setMaximumBlockCount(65537);
        layout->addWidget(output);
        connect(search, &QLineEdit::returnPressed, this, [this, search] {
            if (!output->find(search->text())) {
                output->moveCursor(QTextCursor::Start);
                output->find(search->text());
            }
        });
    }

    void setPlainText(const QString &text) { output->setPlainText(text); }
    void clear() { output->clear(); }
    void appendLine(const QString &line) { output->appendPlainText(line); }

private:
    QPlainTextEdit *output;
};

} // namespace qualification
