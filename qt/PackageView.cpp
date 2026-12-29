#include "PackageView.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "DashboardStyle.h"
#include "ExplorerDialog.h"
#include "ResultMatrix.h"

#include <QButtonGroup>
#include <QClipboard>
#include <QApplication>
#include <QStackedWidget>

namespace {
QLabel *label(const QString &style, const QString &text = {})
{
    auto result = new QLabel(text);
    result->setObjectName(style);
    result->setTextFormat(Qt::PlainText);
    result->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    return result;
}

class EntrySelector final : public QComboBox {
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor("#a6bad5"), 1.6));
        const QPoint center(width() - 16, height() / 2);
        painter.drawPolyline(QPolygon{center + QPoint(-4, -2), center + QPoint(0, 2), center + QPoint(4, -2)});
    }
};
} // namespace

PackageView::PackageView(QString executable, QString workingDir, QString project,
                         QString name, QString selectedArchive, QWidget *parent)
    : QDialog(parent), program(executable), directory(workingDir), package(name), archive(selectedArchive)
{
    setWindowTitle(package.isEmpty() ? tr("Test results") : package);
    setObjectName("dashboard");
    setStyleSheet(qualification::style);
    resize(1180, 740);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 22);
    layout->setSpacing(16);
    auto header = new QHBoxLayout;
    auto heading = new QVBoxLayout;
    heading->setSpacing(4);
    heading->addWidget(label("eyebrow", tr("TESTPIPE   /   QUALIFICATION MATRIX")));
    title = label("title", tr("Test results"));
    heading->addWidget(title);
    header->addLayout(heading, 1);
    entries = new EntrySelector;
    entries->setAccessibleName(tr("Package entry"));
    entries->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    start = new QPushButton(tr("Launch"));
    start->setObjectName("primary");
    start->setMinimumWidth(96);
    stop = new QPushButton(tr("Stop"));
    projectToggle = new QPushButton(tr("Project"));
    projectToggle->setCheckable(true);
    projectToggle->setChecked(true);
    projectToggle->setToolTip(tr("Show or hide project configuration"));
    header->addWidget(projectToggle);
    header->addWidget(entries);
    header->addWidget(start);
    header->addWidget(stop);
    layout->addLayout(header);

    auto actions = new QHBoxLayout;
    config = new QLineEdit(project);
    config->setPlaceholderText(tr("Choose a trusted configuration file"));
    config->setAccessibleName(tr("Project configuration"));
    auto browse = new QPushButton(tr("Browse…"));
    actions->addWidget(config, 1);
    actions->addWidget(browse);
    connect(projectToggle, &QPushButton::toggled, config, &QWidget::setVisible);
    connect(projectToggle, &QPushButton::toggled, browse, &QWidget::setVisible);
    layout->addLayout(actions);
    status = label("muted");
    status->setWordWrap(true);
    status->setMaximumHeight(64);
    status->hide();

    layout->addWidget(status);
    metrics = new QHBoxLayout;
    metrics->setSpacing(10);
    layout->addLayout(metrics);

    auto split = new QSplitter;
    split->setChildrenCollapsible(false);
    split->setHandleWidth(14);
    auto panel = new QFrame;
    panel->setObjectName("panel");
    auto body = new QVBoxLayout(panel);
    body->setContentsMargins(14, 14, 14, 14);
    body->setSpacing(12);
    auto tools = new QHBoxLayout;
    auto tabs = new QButtonGroup(this);
    pages = new QStackedWidget;
    for (const auto &caption : {tr("Matrix"), tr("Results")}) {
        auto tab = new QPushButton(caption);
        tab->setCheckable(true);
        tabs->addButton(tab, tabs->buttons().size());
        tools->addWidget(tab);
        if (tabs->buttons().size() == 1)
            tab->setChecked(true);
    }
    connect(tabs, &QButtonGroup::idClicked, pages, &QStackedWidget::setCurrentIndex);
    search = new QLineEdit;
    search->setPlaceholderText(tr("Search tests, targets or evidence"));
    search->setClearButtonEnabled(true);
    search->setAccessibleName(tr("Search results"));
    tools->addWidget(search, 1);
    body->addLayout(tools);
    table = new QTableWidget(0, 3);
    table->setHorizontalHeaderLabels({tr("Test"), tr("Target"), tr("Outcome")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    matrix = new QTableView;
    model = new qualification::ResultMatrix(table);
    matrix->setModel(model);
    matrix->setItemDelegate(new qualification::CellPainter(matrix));
    matrix->setMouseTracking(true);
    matrix->setObjectName("matrix");
    matrix->verticalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    matrix->verticalHeader()->setMaximumWidth(190);
    matrix->horizontalHeader()->setMinimumSectionSize(24);
    matrix->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    matrix->setAccessibleName(tr("Targets by test"));
    for (QTableView *view : {matrix, static_cast<QTableView *>(table)}) {
        view->setShowGrid(false);
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view->setSelectionMode(QAbstractItemView::SingleSelection);
        view->verticalHeader()->setDefaultSectionSize(42);
        view->horizontalHeader()->setHighlightSections(false);
        pages->addWidget(view);
    }
    empty = label("muted");
    empty->setAlignment(Qt::AlignCenter);
    empty->setWordWrap(true);
    body->addWidget(empty, 1);
    body->addWidget(pages, 1);
    summary = label("muted");
    body->addWidget(summary);

    auto inspector = new QFrame;
    inspector->setObjectName("panel");
    auto info = new QVBoxLayout(inspector);
    info->setContentsMargins(18, 16, 18, 16);
    info->setSpacing(12);
    auto toolbar = new QHBoxLayout;
    toolbar->addWidget(label("eyebrow", tr("EVIDENCE")), 1);
    auto copy = new QPushButton(tr("Copy"));
    toolbar->addWidget(copy);
    info->addLayout(toolbar);
    testName = label("test");
    testName->setWordWrap(true);
    targetName = label("muted");
    detail = label("muted");
    detail->setWordWrap(true);
    info->addWidget(testName);
    info->addWidget(targetName);
    info->addWidget(detail);
    evidence = new QPlainTextEdit;
    evidence->setReadOnly(true);
    evidence->setAccessibleName(tr("Test evidence"));
    info->addWidget(evidence, 1);
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(evidence->toPlainText());
    });
    split->addWidget(panel);
    split->addWidget(inspector);
    split->setSizes({780, 338});
    layout->addWidget(split, 1);
    resetReport();

    connect(browse, &QPushButton::clicked, this, [this] {
        const auto file = QFileDialog::getOpenFileName(this, tr("Select configuration"), directory);
        if (!file.isEmpty())
            config->setText(file);
    });
    connect(config, &QLineEdit::textChanged, this, [this] {
        resetReport();
        status->clear();
        status->hide();
        updateActions();
    });
    connect(&process, &QProcess::stateChanged, this, [this, browse](QProcess::ProcessState state) {
        browse->setEnabled(state == QProcess::NotRunning);
        updateActions();
    });
    connect(start, &QPushButton::clicked, this, &PackageView::launch);
    connect(stop, &QPushButton::clicked, this, [this] { process.closeWriteChannel(); });
    connect(&process, &QProcess::readyReadStandardOutput, this, &PackageView::readOutput);
    connect(&process, &QProcess::finished, this, [this](int code) { finish(code); });
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            status->show();
            status->setText(process.errorString());
        }
    });
    connect(table, &QTableWidget::currentCellChanged, this, &PackageView::selectResult);
    connect(matrix->selectionModel(), &QItemSelectionModel::currentChanged, this, &PackageView::showCell);
    connect(search, &QLineEdit::textChanged, this, &PackageView::filterResults);

    process.setWorkingDirectory(directory);
    if (package.isEmpty()) {
        entries->addItem(tr("Inspect results"), QStringLiteral("inspect"));
        entries->addItem(tr("Run default test"), QStringLiteral("run-default"));
        entries->addItem(tr("Test Explorer"), QStringLiteral("explore"));
        updateActions();
    } else {
        discovering = true;
        process.start(program, {"package", "launch", "--expected-archive", archive, "--describe", package});
    }
}

PackageView::~PackageView()
{
    process.disconnect(this);
    process.closeWriteChannel();
    if (process.state() != QProcess::NotRunning && !process.waitForFinished(2000))
        process.kill();
}

void PackageView::updateActions()
{
    const bool idle = process.state() == QProcess::NotRunning;
    config->setEnabled(idle);
    entries->setEnabled(idle);
    start->setEnabled(idle && entries->count() && !config->text().isEmpty());
    stop->setVisible(!idle && !discovering && !package.isEmpty());
}

void PackageView::populate(const QJsonObject &available)
{
    for (auto it = available.begin(); it != available.end(); ++it) {
        auto entry = it.value().toObject();
        entry.insert("name", it.key());
        auto surface = entry.value("surface").toString("cli");
        QString caption = it.key();
        if (surface == "qt-results-v1")
            surface = tr("Native");
        if (!caption.isEmpty())
            caption[0] = caption.at(0).toUpper();
        entries->addItem(caption + "  ·  " + surface, entry);
        entries->setItemData(entries->count() - 1, it.key() + " · " + entry.value("surface").toString(),
                             Qt::ToolTipRole);
    }
    // Leave room for theme padding around the drop-down arrow.
    entries->setMinimumWidth(entries->sizeHint().width() + entries->fontMetrics().height());

    updateActions();
}

void PackageView::launch()
{
    QStringList arguments;
    serving = false;
    bool explorer = false;
    if (package.isEmpty()) {
        auto action = entries->currentData().toString();
        if (action == "run-default" &&
            QMessageBox::question(this, tr("Run locally"), tr("Execute the configured default test on this computer?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        explorer = action == "explore";
        arguments = {action, config->text()};
    } else {
        auto entry = entries->currentData().toJsonObject();
        QStringList grants;
        for (auto permission : entry.value("permissions").toArray())
            grants.append(permission.toString());
        QMessageBox prompt(QMessageBox::Question, tr("Authorize one launch"),
                           tr("Run %1 / %2 with your user privileges?\n\nConfiguration: %3\nPermissions: %4")
                               .arg(package, entry.value("name").toString(), config->text(), grants.join(", ")),
                           QMessageBox::Yes | QMessageBox::No, this);
        prompt.setTextFormat(Qt::PlainText);
        prompt.setDefaultButton(QMessageBox::No);
        if (prompt.exec() != QMessageBox::Yes)
            return;
        const auto surface = entry.value("surface").toString();
        explorer = surface == "qt-results-v1" && entry.value("args").toArray() == QJsonArray{"explore"};
        serving = surface == "web" || surface == "wasm";
        arguments = {"package", "launch", "--watch-stdin", "--expected-archive", archive,
                     "--config", config->text(), "--allow", grants.join(","),
                     package, entry.value("name").toString()};
    }
    if (explorer) {
        if (!package.isEmpty())
            arguments.removeAt(2);
        qualification::ExplorerDialog dialog(program, directory, arguments, {}, this);
        dialog.exec();
        return;
    }
    output.clear();
    overflow = false;
    status->show();
    status->setText(tr("Running…"));
    process.start(program, arguments);
}

void PackageView::readOutput()
{
    output += process.readAllStandardOutput();
    if (output.size() > 40 * 1024 * 1024) {
        overflow = true;
        process.closeWriteChannel();
        output.clear();
        return;
    }
    if (!serving || !output.contains('\n'))
        return;
    serving = false;
    const auto url = QUrl::fromEncoded(output.left(output.indexOf('\n')).trimmed());
    if (url.scheme() == "http" && url.host() == "127.0.0.1" && url.port() > 0 && url.userInfo().isEmpty()) {
        status->setText(url.toString());
        QDesktopServices::openUrl(url);
    } else {
        process.closeWriteChannel();
        status->setText(tr("Expected an IPv4 loopback HTTP address."));
    }
}

void PackageView::finish(int code)
{
    readOutput();
    const auto data = QJsonDocument::fromJson(output).object();
    const auto errors = QString::fromUtf8(process.readAllStandardError()).left(2048);
    status->show();
    if (overflow) {
        status->setText(tr("Package output exceeded the display limit."));
    } else if (discovering && code == 0) {
        status->hide();
        populate(data.value("entries").toObject());
    } else if (data.value("schema").toInt() == 1 && data.value("results").isArray()) {
        display(data);
    } else {
        status->setText(errors.isEmpty() ? tr("Process exited with code %1").arg(code) : errors);
        evidence->setPlainText(QString::fromUtf8(output.left(65536)));
    }
    discovering = false;
    updateActions();
}

void PackageView::resetReport()
{
    title->setText(tr("Test results"));
    outcomeFilter.clear();
    while (auto item = metrics->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    table->setRowCount(0);
    search->clear();
    filterResults();
}

void PackageView::selectResult(int row)
{
    evidence->clear();
    evidence->setPlaceholderText(tr("Select a matrix cell to inspect its evidence."));
    testName->setText(tr("Select a result"));
    targetName->clear();
    detail->clear();
    detail->setToolTip({});
    if (row < 0 || !table->item(row, 0))
        return;
    const auto cell = model->position(row);
    if (cell.isValid() && matrix->currentIndex() != cell) {
        QSignalBlocker block(matrix->selectionModel());
        matrix->setCurrentIndex(cell);
    }
    const auto item = table->item(row, 0);
    const auto outcome = table->item(row, 2)->text();
    testName->setText(item->text());
    targetName->setText(table->item(row, 1)->text() + "   /   " + outcome.toUpper());
    targetName->setStyleSheet(QString("#dashboard QLabel#muted { color: %1; font-weight: 600; }")
                                  .arg(qualification::tone(outcome).name()));
    const auto description = item->data(Qt::UserRole + 1).toString();
    detail->setText(description.left(160));
    detail->setToolTip(description);
    auto content = item->data(Qt::UserRole + 2).toString();
    if (description.size() > 160)
        content.prepend(description + "\n\n");
    evidence->setPlainText(content);
    evidence->setPlaceholderText(tr("No evidence attached."));
}

void PackageView::showCell(const QModelIndex &index)
{
    const auto runs = model->runs(index);
    if (runs.isEmpty()) {
        table->setCurrentItem(nullptr);
        selectResult(-1);
        testName->setText(tr("No matching result"));
        return;
    }
    table->selectRow(runs.last());
    selectResult(runs.last());
    if (runs.size() > 1)
        detail->setText(tr("Showing the last of %1 results. Open Results for all runs.").arg(runs.size()));
}

void PackageView::filterResults()
{
    int visible = 0;
    for (int row = 0; row < table->rowCount(); ++row) {
        const auto text = table->item(row, 0)->data(Qt::UserRole).toString();
        bool match = outcomeFilter.isEmpty() || table->item(row, 2)->text() == outcomeFilter;
        match = match && text.contains(search->text(), Qt::CaseInsensitive);
        table->setRowHidden(row, !match);
        if (match)
            ++visible;
    }
    model->rebuild();
    pages->setVisible(visible > 0);
    empty->setVisible(!visible);
    empty->setText(table->rowCount() ? tr("No matches. Change your search or outcome filter.")
                                     : tr("Choose a project and launch an inspection to load the matrix."));
    summary->setText(tr("%1 targets    /    %2 tests    /    %3 of %4 results")
                         .arg(model->rowCount()).arg(model->columnCount()).arg(visible).arg(table->rowCount()));
    selectResult(-1);
    if (!visible)
        return;
    const bool compact = model->columnCount() > 6;
    auto header = matrix->horizontalHeader();
    header->setMinimumSectionSize(compact ? 24 : 108);
    header->setSectionResizeMode(QHeaderView::Stretch);
    matrix->verticalHeader()->setDefaultSectionSize(compact ? 34 : 44);
    matrix->setCurrentIndex(model->index(0, 0));
    showCell(matrix->currentIndex());
}

void PackageView::display(const QJsonObject &report)
{
    resetReport();
    status->clear();
    status->hide();

    projectToggle->setChecked(false);
    title->setText(report.value("project").toString());
    QMap<QString, int> counts;
    for (const auto value : report.value("results").toArray()) {
        const auto result = value.toObject();
        const int row = table->rowCount();
        table->insertRow(row);
        const auto outcome = result.value("outcome").toString();
        ++counts[outcome];
        QStringList lines{result.value("test").toString(), result.value("target").toString(),
                          outcome, result.value("detail").toString()};
        for (auto record : result.value("evidence").toArray()) {
            const auto item = record.toObject();
            lines << item.value("label").toString() + "\n" + item.value("text").toString();
        }
        for (int column = 0; column < 3; ++column)
            table->setItem(row, column, new QTableWidgetItem(lines.at(column)));
        table->item(row, 2)->setForeground(qualification::tone(outcome));
        table->item(row, 0)->setData(Qt::UserRole, lines.join("\n"));
        table->item(row, 0)->setData(Qt::UserRole + 1, lines.at(3));
        table->item(row, 0)->setData(Qt::UserRole + 2, lines.mid(4).join("\n\n"));
    }
    auto group = new QButtonGroup(this);
    for (const QString &key : QStringList{"", "passed", "failed", "blocked", "timeout", "skipped", "unknown"}) {
        if (!key.isEmpty() && !counts.contains(key))
            continue;
        auto button = new QPushButton;
        button->setCursor(Qt::PointingHandCursor);
        button->setCheckable(true);
        button->setChecked(key.isEmpty());
        button->setObjectName("metric");
        const QString name = key.isEmpty() ? tr("All results") : key.left(1).toUpper() + key.mid(1);
        const int total = key.isEmpty() ? table->rowCount() : counts.value(key);
        button->setAccessibleName(tr("%1 %2").arg(name).arg(total));
        button->setStyleSheet(QString(R"(
            #dashboard QPushButton#metric { background: #181f2a; border: 1px solid #2c3747; border-radius: 10px; min-height: 76px; padding: 0; }
            #dashboard QPushButton#metric:hover { background: #202b3b; }
            #dashboard QPushButton#metric:checked { background: #1e2b3c; border-color: %1; }
            #dashboard QLabel#number { color: %1; font-size: 24px; font-weight: 700; }
        )").arg(qualification::tone(key).name()));
        auto content = new QVBoxLayout(button);
        content->setContentsMargins(16, 10, 16, 10);
        content->setSpacing(3);
        content->addWidget(label("muted", name));
        content->addWidget(label("number", QString::number(total)));
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        group->addButton(button);
        metrics->addWidget(button, 1);
        connect(button, &QPushButton::clicked, this, [this, key] {
            outcomeFilter = key;
            filterResults();
        });
    }
    group->setParent(group->buttons().first());
    filterResults();
}
