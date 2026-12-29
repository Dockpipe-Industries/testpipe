#include "TestWorkspace.h"
#include <LauncherDisplayPackage.h>

namespace qualification {
class TestSurface final : public LauncherDisplaySurface {
public:
    TestSurface(const QJsonObject &context, QWidget *parent) : LauncherDisplaySurface(parent)
    {
        const auto root = context.value("root").toString();
        const auto program = context.value("cli").toString();
        const auto id = context.value("id").toString();
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        if (id == "testpipe.explorer") {
            const auto workspace = TestWorkspace::locate(root, context.value("selected").toString());
            if (workspace.file.isEmpty() || program.isEmpty()) {
                layout->addWidget(new QLabel(tr("Choose a configured local project with tests.json or project.json and a trusted Dockpipe CLI.")));
                return;
            }
            QStringList args{"package", "launch", "--config", workspace.file, "--allow",
                             "host-exec,read-report,run-tests,write-history", "testpipe", "explorer"};
            auto dialog = new ExplorerDialog(program, QFileInfo(workspace.file).absolutePath(), args, workspace.filter, this);
            dialog->setWindowFlags(Qt::Widget);
            layout->addWidget(dialog);
        } else {
            auto summary = new TestSummary(id == "testpipe.campaigns", program, this);
            summary->setDirectory(root);
            layout->addWidget(summary);
        }
    }

    void setActive(bool active) override { setEnabled(active); }
    void closeDisplay() override { setActive(false); }
};

class TestPipePlugin final : public QObject, public LauncherDisplayPackage {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID LauncherDisplayPackage_iid FILE "plugin.json")
    Q_INTERFACES(LauncherDisplayPackage)
public:
    void initialize(const QString &) override {}
    LauncherDisplaySurface *createDisplay(const QJsonObject &options, QWidget *parent) override
    {
        return new TestSurface(options, parent);
    }
};
}

#include "TestPipePlugin.moc"
