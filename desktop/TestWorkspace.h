#pragma once

#include "../qt/ExplorerDialog.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QListView>
#include <QMenu>
#include <QTimer>
#include <QTreeView>

namespace qualification {
struct TestWorkspace {
    QString file;
    QString filter;

    static QJsonObject read(const QString &path)
    {
        QFile file(path);
        QFileInfo info(path);
        if (!info.isFile() || info.isSymLink() || info.size() > 32 * 1024 * 1024 ||
            !file.open(QIODevice::ReadOnly))
            return {};
        return QJsonDocument::fromJson(file.read(32 * 1024 * 1024)).object();
    }

    static TestWorkspace locate(const QString &root, const QString &selected)
    {
        if (root.isEmpty() || selected.isEmpty())
            return {};
        const QString base = QFileInfo(root).canonicalFilePath();
        const QString path = QFileInfo(selected).canonicalFilePath();
        if (base.isEmpty() || path.isEmpty())
            return {};
        const auto relative = QDir(base).relativeFilePath(path);
        if (relative == ".." || relative.startsWith("../") || QDir::isAbsolutePath(relative))
            return {};

        const QFileInfo item(path);
        QDir folder = item.isDir() ? QDir(path) : item.absoluteDir();
        for (;;) {
            QStringList names{"tests.json", "project.json"};
            if (item.suffix() == "json" && item.absoluteDir() == folder)
                names.prepend(item.fileName());
            for (const auto &name : names) {
                const auto config = folder.filePath(name);
                const auto data = read(config);
                if (data.value("schema").toInt() != 1 || !data.value("project").isString() ||
                    (!data.value("tests").isArray() && !data.value("adapters").isArray()))
                    continue;
                QString filter;
                if (config != path && folder.absolutePath() != path) {
                    const auto inside = folder.relativeFilePath(path);
                    for (const auto &value : data.value("adapters").toArray()) {
                        const auto suite = value.toObject();
                        const auto scope = QDir::cleanPath(suite.value("path").toString());
                        if (!scope.isEmpty() && (scope == inside || inside.startsWith(scope + "/"))) {
                            filter = suite.value("id").toString() + "/";
                            break;
                        }
                    }
                    if (filter.isEmpty())
                        filter = item.fileName();
                }
                return {config, filter};
            }
            if (folder.absolutePath() == base || !folder.cdUp())
                return {};
        }
    }

    void open(const QString &program, QWidget *parent) const
    {
        if (file.isEmpty()) {
            QMessageBox::information(parent, QObject::tr("Test Explorer"),
                QObject::tr("Add a tests.json or project.json test configuration to this project first."));
            return;
        }
        if (program.isEmpty()) {
            QMessageBox::warning(parent, QObject::tr("Test Explorer"), QObject::tr("Select a trusted Dockpipe CLI."));
            return;
        }
        QMessageBox prompt(QMessageBox::Question, QObject::tr("Open Test Explorer"),
            QObject::tr("Launch the installed testpipe package for %1?\n"
                        "This allows local execution and history storage. Discovery and test runs require confirmation.")
                .arg(file), QMessageBox::Yes | QMessageBox::No, parent);
        prompt.setDefaultButton(QMessageBox::No);
        prompt.setTextFormat(Qt::PlainText);
        if (prompt.exec() != QMessageBox::Yes)
            return;
        QStringList args{"package", "launch", "--config", file, "--allow",
                         "host-exec,read-report,run-tests,write-history", "testpipe", "explorer"};
        ExplorerDialog dialog(program, QFileInfo(file).absolutePath(), args, filter, parent);
        dialog.exec();
    }

};

class TestSummary final : public QWidget {
public:
    TestSummary(bool campaigns, const QString &cli, QWidget *parent) : QWidget(parent), campaigns(campaigns), program(cli)
    {
        auto layout = new QVBoxLayout(this);
        auto heading = new QLabel(campaigns ? tr("Test campaigns") : tr("Recent test results"));
        auto font = heading->font();
        font.setBold(true);
        heading->setFont(font);
        layout->addWidget(heading);
        summary = new QLabel;
        summary->setTextFormat(Qt::PlainText);
        summary->setWordWrap(true);
        layout->addWidget(summary, 1);
        auto open = new QPushButton(tr("Open Test Explorer"));
        layout->addWidget(open);
        connect(open, &QPushButton::clicked, this, [this] {
            TestWorkspace::locate(directory, directory).open(program, this);
            refresh();
        });
        auto timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this] {
            if (isVisible())
                refresh();
        });
        timer->start(5000);
    }

    void setDirectory(const QString &path)
    {
        directory = path;
        refresh();
    }

private:
    bool campaigns;
    QString program;
    QLabel *summary;
    QString directory;
    QString previous;
    qint64 modified = -1;

    void refresh()
    {
        auto workspace = TestWorkspace::locate(directory, directory);
        if (workspace.file.isEmpty()) {
            previous.clear();
            summary->setText(tr("Open a local project with tests.json or project.json."));
            return;
        }
        const auto folder = workspace.file + ".explorer";
        if (QFileInfo(folder).isSymLink()) {
            previous.clear();
            summary->setText(tr("Cannot load linked history."));
            return;
        }
        const auto path = folder + "/history.json";
        const auto timestamp = QFileInfo(path).lastModified().toMSecsSinceEpoch();
        if (previous == path && modified == timestamp)
            return;
        previous = path;
        modified = timestamp;
        const auto data = TestWorkspace::read(path);
        QStringList lines;
        if (campaigns) {
            const auto groups = data.value("campaigns").toObject();
            for (auto it = groups.begin(); it != groups.end() && lines.size() < 5; ++it) {
                const auto group = it.value().toObject();
                lines << tr("%1   ·   %2   ·   %3 tests").arg(it.key(), group.value("status").toString())
                             .arg(group.value("tests").toArray().size());
            }
        } else {
            const auto history = data.value("history").toArray();
            for (int index = history.size() - 1; index >= 0 && lines.size() < 5; --index) {
                const auto result = history.at(index).toObject().value("result").toObject();
                lines << result.value("outcome").toString().toUpper() + "    " + result.value("test").toString();
            }
        }
        summary->setText(lines.isEmpty() ? tr("No recorded activity yet.") : lines.join("\n"));
    }
};
} // namespace qualification
