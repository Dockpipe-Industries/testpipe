#pragma once

#include "DashboardStyle.h"
#include "TreeGrid.h"
#ifdef TESTPIPE_PIPEKIT
#include "../native/ActionSurface.h"
#endif
#include "LogViewer.h"
#include "DiffViewer.h"
#include <QTabWidget>
#include "ResultMatrix.h"
#include <QComboBox>
#include <QDialog>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QVBoxLayout>

namespace qualification {

// The package owns discovery, execution and history. The host submits IDs only.
class ExplorerDialog final : public QDialog {
public:
    ExplorerDialog(const QString &program, const QString &directory, const QStringList &arguments,
                   const QString &filter, QWidget *parent = nullptr) : QDialog(parent)
    {
        setObjectName("dashboard");
        setWindowTitle(tr("TestPipe · Test Explorer"));
        setStyleSheet(QString::fromLatin1(qualification::style) +
            "QDialog#dashboard { background: #162338; }"
            "#dashboard QTabWidget::pane { border: none; }");
        resize(1130, 690);
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(24, 22, 24, 20);
        layout->setSpacing(16);
        auto header = new QHBoxLayout;
        title = new QLabel(tr("TestPipe · Test Explorer"));
        title->setObjectName("title");
        title->setTextFormat(Qt::PlainText);
        auto heading = new QVBoxLayout;
        heading->setSpacing(4);
        auto section = new QLabel(tr("TESTPIPE    /    TEST EXPLORER"));
        section->setObjectName("eyebrow");
        heading->addWidget(section);
        heading->addWidget(title);
        header->addLayout(heading, 1);
#ifdef TESTPIPE_PIPEKIT
        actions = createActionSurface(this, [this](const QString &intent) { dispatch(intent); });
        controls.append(actions);
        header->addWidget(actions);
#endif
#ifndef TESTPIPE_PIPEKIT
        button(header, tr("Discover"), "discover");
        button(header, tr("New campaign"), "create");
        button(header, tr("Run selected"), "run")->setObjectName("primary");
#endif
        layout->addLayout(header);

        auto tools = new QHBoxLayout;
        campaigns = new QComboBox;
        campaigns->setAccessibleName(tr("Campaign"));
        campaigns->setMinimumWidth(180);
        tools->addWidget(campaigns);
        search = new QLineEdit(filter);
        search->setPlaceholderText(tr("Filter by suite, case or source"));
        search->setClearButtonEnabled(true);
        tools->addWidget(search, 1);
#ifndef TESTPIPE_PIPEKIT
        button(tools, tr("Run remaining"), "next");
        button(tools, tr("Retry failed"), "retry");
        button(tools, tr("Cancel campaign"), "cancel");
#endif
        pause = new QPushButton(tr("Pause"));
        tools->addWidget(pause);
        layout->addLayout(tools);

        auto summary = new QHBoxLayout;
        summary->setSpacing(10);
        for (const QString &name : {"passed", "failed", "pending", "skipped"}) {
            auto metric = new QLabel;
            metric->setStyleSheet(QString("QLabel { color: %1; font-weight: 600; }").arg(tone(name).name()));
            metrics.insert(name, metric);
            summary->addWidget(metric);
        }
        summary->addStretch();
        revision = new QLabel;
        revision->setTextFormat(Qt::PlainText);
        revision->setObjectName("muted");
        summary->addWidget(revision);
        layout->addLayout(summary);

        auto split = new QSplitter;
        split->setHandleWidth(12);
        cases = new TreeGrid;
        cases->setHeaderLabels({tr("Suite / test"), tr("Adapter"), tr("Latest"), tr("Duration")});
        cases->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        cases->setItemDelegateForColumn(2, new CellPainter(cases));
        split->addWidget(cases);
        auto panel = new QFrame;
        panel->setObjectName("panel");
        auto inspector = new QVBoxLayout(panel);
        auto caption = new QLabel(tr("RUN HISTORY"));
        inspector->setContentsMargins(16, 16, 16, 16);
        caption->setObjectName("eyebrow");
        inspector->addWidget(caption);
        attempts = new QComboBox;
        inspector->addWidget(attempts);
        tabs = new QTabWidget;
        tabs->setTabBarAutoHide(true);
        evidence = new LogViewer;
        comparison = new DiffViewer;
        tabs->addTab(evidence, tr("Output"));
        tabs->addTab(comparison, tr("Changes from previous"));
        inspector->addWidget(tabs);
        split->addWidget(panel);
        split->setSizes({710, 350});
        layout->addWidget(split, 1);
        status = new QLabel;
        status->setTextFormat(Qt::PlainText);
        status->setWordWrap(true);
        layout->addWidget(status);

        connect(pause, &QPushButton::clicked, this, [this] {
            queue.clear();
            status->setText(tr("Pausing after the active test finishes…"));
        });
        connect(campaigns, &QComboBox::activated, this, [this] { send("view"); });
        connect(search, &QLineEdit::textChanged, this, [this] { filterRows(); });
        connect(cases, &QTreeWidget::currentItemChanged, this, [this] { inspect(); });
        connect(attempts, &QComboBox::currentIndexChanged, this, [this] {
            auto current = attempts->currentData().toString();
            evidence->setPlainText(current);
            if (attempts->currentIndex() > 0)
                comparison->compare(attempts->itemData(attempts->currentIndex() - 1).toString(), current);
            else
                comparison->clear();
        });
        connect(&process, &QProcess::readyReadStandardOutput, this, [this] { receive(); });
        connect(&process, &QProcess::errorOccurred, this, [this] { failed(process.errorString()); });
        connect(&process, &QProcess::finished, this, [this] {
            failed(QString::fromUtf8(process.readAllStandardError()).left(500));
        });
        process.setWorkingDirectory(directory);
        process.start(program, arguments);
        send("view");
    }

    ~ExplorerDialog() override
    {
        process.disconnect(this);
        process.closeWriteChannel();
        if (process.state() != QProcess::NotRunning && !process.waitForFinished(1500))
            process.kill();
    }

    void done(int result) override
    {
        if (busy) {
            queue.clear();
            status->setText(tr("Waiting for the bounded operation to finish. Close again when idle."));
            return;
        }
        QDialog::done(result);
    }

private:
    QProcess process;
    QJsonObject data;
    QLabel *title;
    QLabel *status;
    QLabel *revision;
    QHash<QString, QLabel *> metrics;
#ifdef TESTPIPE_PIPEKIT
    QWidget *actions;
#endif
    QComboBox *campaigns;
    QLineEdit *search;
    TreeGrid *cases;
    QComboBox *attempts;
    LogViewer *evidence;
    DiffViewer *comparison;
    QTabWidget *tabs;
    QPushButton *pause;
    QList<QWidget *> controls;
    QStringList pending;
    QStringList failures;
    QStringList queue;
    QString operation;
    QString active;
    bool busy = false;

#ifndef TESTPIPE_PIPEKIT
    QPushButton *button(QHBoxLayout *layout, const QString &text, const QString &intent)
    {
        auto control = new QPushButton(text);
        controls.append(control);
        layout->addWidget(control);
        connect(control, &QPushButton::clicked, this, [this, intent] { dispatch(intent); });
        return control;
    }
#endif

    void dispatch(const QString &intent)
    {
        if (busy)
            return;
        if (intent == "discover") {
            if (confirm(tr("Collect tests? Discovery can execute project code.")))
                send("discover");
        } else if (intent == "create") {
            auto ids = selection();
            if (ids.empty()) {
                status->setText(tr("Select one or more tests first."));
                return;
            }
            auto name = QInputDialog::getText(this, tr("New campaign"),
                tr("Name for %1 selected tests").arg(ids.size())).trimmed();
            if (!name.isEmpty())
                send("create", {{"campaign", name}, {"tests", QJsonArray::fromStringList(ids)}});
        } else if (intent == "run") {
            begin(selection(), "run");
        } else if (intent == "next") {
            begin(pending, "next");
        } else if (intent == "retry") {
            begin(failures, "retry");
        } else if (intent == "cancel") {
            if (!campaign().isEmpty() && confirm(tr("Cancel this campaign and retain its history?")))
                send("cancel");
        }
    }

    bool confirm(const QString &text)
    {
        QMessageBox dialog(QMessageBox::Question, tr("Local execution"), text,
                           QMessageBox::Yes | QMessageBox::No, this);
        dialog.setTextFormat(Qt::PlainText);
        dialog.setDefaultButton(QMessageBox::No);
        return dialog.exec() == QMessageBox::Yes;
    }

    QString campaign() const { return campaigns->currentData().toString(); }

    QStringList selection() const
    {
        return cases->selectedKeys();
    }

    void begin(const QStringList &ids, const QString &action)
    {
        if (ids.isEmpty()) {
            status->setText(tr("No eligible tests. Select cases or choose a campaign."));
            return;
        }
        if (!confirm(tr("Run %1 tests locally, starting with %2?").arg(ids.size()).arg(ids.first())))
            return;
        queue = ids;
        operation = action;
        advance();
    }

    void advance()
    {
        active = queue.takeFirst();
        send(operation, {{"id", active}});
        status->setText(tr("Running %1    /    %2 queued").arg(active).arg(queue.size()));
    }

    void enableControls(bool enabled)
    {
        campaigns->setEnabled(enabled);
        for (auto control : controls)
            control->setEnabled(enabled);
        pause->setVisible(!queue.isEmpty());
    }

    void failed(const QString &message)
    {
        queue.clear();
        busy = false;
        enableControls(false);
        status->setText(tr("Explorer stopped. %1").arg(message));
    }

    void send(const QString &action, QJsonObject fields = {})
    {
        if (busy)
            return;
        fields.insert("action", action);
        if (!fields.contains("campaign"))
            fields.insert("campaign", campaign());
        busy = true;
        enableControls(false);
        status->setText(tr("Loading %1…").arg(action));
        process.write(QJsonDocument(fields).toJson(QJsonDocument::Compact) + "\n");
    }

    void receive()
    {
        if (process.bytesAvailable() > 40 * 1024 * 1024) {
            process.kill();
            failed(tr("Response too large"));
            return;
        }
        if (!process.canReadLine())
            return;
        auto reply = QJsonDocument::fromJson(process.readLine()).object();
        busy = false;
        if (reply.contains("error") || !reply.contains("catalog")) {
            queue.clear();
            enableControls(true);
            status->setText(reply.value("error").toString(tr("Invalid explorer response")));
            return;
        }
        data = reply;
        render();
        if (!queue.isEmpty())
            advance();
        else
            enableControls(true);
    }

    void filterRows()
    {
        cases->filter(search->text());
    }

    void render()
    {
        title->setText(data.value("project").toString());
        auto groups = data.value("campaigns").toObject();
        auto current = data.value("campaign").toString();
        campaigns->clear();
        campaigns->addItem(tr("All tests"), QString());
        for (auto it = groups.begin(); it != groups.end(); ++it)
            campaigns->addItem(it.key(), it.key());
        campaigns->setCurrentIndex(campaigns->findData(current));
        auto group = groups.value(current).toObject();
#ifdef TESTPIPE_PIPEKIT
        showCampaignActions(actions, !current.isEmpty());
#endif
        revision->setText(tr("Revision   %1").arg(group.value("revision").toString(data.value("revision").toString())));
        QHash<QString, int> counts;
        QHash<QString, QJsonObject> latest;
        for (const auto &value : data.value("history").toArray()) {
            auto attempt = value.toObject();
            if (!current.isEmpty() || attempt.value("revision") == data.value("revision"))
                latest.insert(attempt.value("result").toObject().value("test").toString(), attempt);
        }

        pending.clear();
        failures.clear();
        QStringList ids;
        QHash<QString, QJsonObject> catalog;
        for (const auto &value : data.value("catalog").toArray()) {
            const auto test = value.toObject();
            const auto id = test.value("id").toString();
            catalog.insert(id, test);
            if (current.isEmpty())
                ids.append(id);
        }
        if (!current.isEmpty())
            for (const auto &id : group.value("tests").toArray())
                ids.append(id.toString());

        cases->resetGroups();
        QTreeWidgetItem *selected = nullptr;
        int maximum = 1;
        for (const auto &id : ids)
            maximum = qMax(maximum, latest.value(id).value("durationMs").toInt());
        for (const auto &id : ids) {
            auto attempt = latest.value(id);
            auto outcome = attempt.value("result").toObject().value("outcome").toString("pending");
            if (!current.isEmpty()) {
                if (outcome == "pending")
                    pending.append(id);
                else if (outcome != "passed" && outcome != "skipped")
                    failures.append(id);
            }
            ++counts[metrics.contains(outcome) ? outcome : "failed"];
            auto entry = catalog.value(id);
            auto adapter = entry.value("adapter").toString(tr("Discover"));
            int elapsed = attempt.value("durationMs").toInt();
            auto duration = attempt.isEmpty() ? QString() : tr("%1 ms").arg(elapsed);
            auto suite = entry.value("suite").toString();
            if (suite.isEmpty())
                suite = id.contains('/') ? id.section('/', 0, 0) : tr("Local tests");
            auto item = cases->addRow(suite, {id, adapter, outcome, duration}, id,
                                      entry.value("source").toString());
            if (!attempt.isEmpty())
                item->setBackground(3, QColor(219, 142, 55, 15 + 90 * elapsed / maximum));
            if (!selected || id == active)
                selected = item;
        }
        filterRows();
        if (selected && !selected->isHidden())
            cases->setCurrentItem(selected);
        inspect();
        for (auto it = metrics.begin(); it != metrics.end(); ++it) {
            auto label = it.key() == "failed" ? tr("need attention") : it.key();
            it.value()->setText(tr("%1  %2").arg(counts.value(it.key())).arg(label));
        }
        status->setObjectName("muted");
        auto total = data.value("history").toArray().size();
        QString summary = ids.size() == 1 ? tr("1 test") : tr("%1 tests").arg(ids.size());
        summary += total == 1 ? tr("    /    1 attempt") : tr("    /    %1 attempts").arg(total);
        if (!current.isEmpty())
            summary += "    /    " + group.value("status").toString();
        status->setText(summary);
    }

    void inspect()
    {
        attempts->clear();
        evidence->clear();
        auto item = cases->currentItem();
        if (!item)
            return;
        for (const auto &entry : data.value("history").toArray()) {
            const auto attempt = entry.toObject();
            const auto result = attempt.value("result").toObject();
            if (result.value("test").toString() != item->data(0, Qt::UserRole).toString())
                continue;
            QStringList lines{result.value("detail").toString(), attempt.value("revision").toString()};
            for (auto value : result.value("evidence").toArray()) {
                auto record = value.toObject();
                lines << record.value("label").toString() << record.value("text").toString();
            }
            attempts->addItem(tr("#%1   %2   %3 ms").arg(attempts->count() + 1)
                .arg(result.value("outcome").toString()).arg(attempt.value("durationMs").toInt()), lines.join("\n"));
        }
        attempts->setCurrentIndex(attempts->count() - 1);
        tabs->setTabVisible(1, attempts->count() > 1);
    }
};
} // namespace qualification
