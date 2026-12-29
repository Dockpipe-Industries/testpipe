#include "../qt/ExplorerDialog.h"
#include "../qt/PackageView.h"
#include "../qt/ResultMatrix.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QMessageBox>
#include <QLineEdit>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyleOptionComboBox>
#include <QTableWidget>
#include <QTest>
#include <QTimer>

class ViewTest : public QObject {
    Q_OBJECT
private slots:
#ifdef TESTPIPE_PIPEKIT
    void nativeActions()
    {
        const auto package = qEnvironmentVariable("TEST_PACKAGE");
        const auto config = qEnvironmentVariable("TEST_CONFIG");
        QStringList args{"explore", config};
        if (!package.isEmpty()) {
            args = {"package", "launch", "--expected-archive", qEnvironmentVariable("TEST_ARCHIVE"),
                    "--config", config, "--allow", "host-exec,read-report,run-tests,write-history",
                    package, "explorer"};
        }
        qualification::ExplorerDialog dialog(qEnvironmentVariable("TEST_PROGRAM"),
                                             QDir::currentPath(), args, {});
        dialog.show();
        auto surface = dialog.findChild<QWidget *>("pipekit-actions");
        auto output = dialog.findChild<QPlainTextEdit *>("attempt-output");
        auto tree = dialog.findChild<QTreeWidget *>();
        QVERIFY(surface && output && tree);
        QTRY_VERIFY(surface->isEnabled() && tree->topLevelItemCount() > 0);
        tree->setCurrentItem(tree->topLevelItem(0)->child(0));
        QTimer respond;
        int prompts = 0;
        connect(&respond, &QTimer::timeout, this, [&] {
            if (auto input = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) {
                input->setTextValue(package.isEmpty() ? "Standalone" : "Managed");
                input->accept();
            }
            if (auto prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                ++prompts;
                prompt->button(prompts == 1 ? QMessageBox::No : QMessageBox::Yes)->click();
            }
        });
        respond.start(20);
        // Reverse entry must land on Run selected, not a hidden campaign action.
        QFocusEvent enter(QEvent::FocusIn, Qt::BacktabFocusReason);
        QApplication::sendEvent(surface, &enter);
        QTest::keyClick(surface, Qt::Key_Return);
        QCOMPARE(prompts, 1);
        QVERIFY(surface->isEnabled());
        QTest::mouseClick(surface, Qt::LeftButton, Qt::NoModifier, QPoint(surface->width() * 5 / 6, 36));
        QCOMPARE(prompts, 2);
        QTRY_VERIFY(surface->isEnabled());
        QTRY_VERIFY(output->toPlainText().contains("Freezing point verified"));

        const int row = surface->height();
        QTest::mouseClick(surface, Qt::LeftButton, Qt::NoModifier, QPoint(surface->width() / 2, row / 2));
        QTRY_COMPARE(surface->height(), row * 2);
        QVERIFY(output->toPlainText().isEmpty());
        QCOMPARE(prompts, 2);
        QTest::mouseClick(surface, Qt::LeftButton, Qt::NoModifier,
                          QPoint(surface->width() / 6, row + row / 2));
        QCOMPARE(prompts, 3);
        QTRY_VERIFY(surface->isEnabled());
        QTRY_VERIFY(output->toPlainText().contains("Freezing point verified"));
    }
#endif
    void repeatedRuns()
    {
        QTableWidget list(3, 3);
        for (int row = 0; row < 3; ++row) {
            list.setItem(row, 0, new QTableWidgetItem("conversion"));
            list.setItem(row, 1, new QTableWidgetItem(row == 2 ? "web" : "desktop"));
            list.setItem(row, 2, new QTableWidgetItem(row == 0 ? "failed" : "passed"));
        }
        qualification::ResultMatrix matrix(&list);
        matrix.rebuild();
        QCOMPARE(matrix.columnCount(), 1);
        QCOMPARE(matrix.rowCount(), 2);
        QCOMPARE(matrix.runs(matrix.index(0, 0)), QList<int>({0, 1}));
        QCOMPARE(matrix.position(1).data().toString(), QString("passed"));

        list.setRowHidden(1, true);
        matrix.rebuild();
        QCOMPARE(matrix.position(0).data().toString(), QString("failed"));
        QVERIFY(!matrix.position(1).isValid());
        QCOMPARE(matrix.position(2).row(), 1);
    }

    void execution()
    {
        const QString package = qEnvironmentVariable("TEST_PACKAGE");
        PackageView view(qEnvironmentVariable("TEST_PROGRAM"), QDir::currentPath(),
                         qEnvironmentVariable("TEST_CONFIG"), package, qEnvironmentVariable("TEST_ARCHIVE"));
        view.show();
        auto table = view.findChild<QTableWidget *>();
        auto entries = view.findChild<QComboBox *>();
        auto evidence = view.findChild<QPlainTextEdit *>();
        QPushButton *start = nullptr;
        for (auto button : view.findChildren<QPushButton *>())
            if (button->text() == "Launch")
                start = button;
        QVERIFY(start);
        QTRY_VERIFY(entries->count() >= 2);
        // Managed entries arrive after the dialog has already been shown.
        QStyleOptionComboBox option;
        option.initFrom(entries);
        const auto field = entries->style()->subControlRect(
            QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, entries);
        for (int index = 0; index < entries->count(); ++index) {
            const auto label = entries->itemText(index);
            QVERIFY2(field.width() >= entries->fontMetrics().horizontalAdvance(label), qPrintable(label));
        }

        QTimer accept;
        connect(&accept, &QTimer::timeout, this, [] {
            auto prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (prompt)
                prompt->button(QMessageBox::Yes)->click();
        });
        accept.start(20);
        start->click();
        QTRY_COMPARE(table->rowCount(), 2);
        auto matrix = view.findChild<QTableView *>("matrix");
        QVERIFY(matrix && matrix->isVisible());
        QCOMPARE(matrix->model()->columnCount(), 2);
        QCOMPARE(matrix->model()->rowCount(), 2);
        matrix->setCurrentIndex(matrix->model()->index(1, 1));
        QVERIFY(evidence->toPlainText().contains("Expected"));
        matrix->setCurrentIndex(matrix->model()->index(0, 1));
        QVERIFY(evidence->toPlainText().isEmpty());

        const auto metrics = view.findChildren<QPushButton *>("metric");
        QCOMPARE(metrics.size(), 3);
        for (auto metric : metrics) {
            auto number = metric->findChild<QLabel *>("number");
            QVERIFY(number);
            QTRY_VERIFY(number->height() >= number->fontMetrics().height());
            if (metric->accessibleName() == "Failed 1")
                QTest::mouseClick(metric, Qt::LeftButton);
        }
        QCOMPARE(matrix->model()->rowCount(), 1);
        QCOMPARE(matrix->model()->index(0, 0).data().toString(), QString("failed"));
        QVERIFY(evidence->toPlainText().contains("Expected"));
        metrics.first()->click();
        QLineEdit *search = nullptr;
        for (auto field : view.findChildren<QLineEdit *>()) {
            if (field->accessibleName() == "Search results")
                search = field;
        }
        QVERIFY(search);
        search->setText("unmatched");
        QCOMPARE(matrix->model()->rowCount(), 0);
        QVERIFY(evidence->toPlainText().isEmpty());
        search->setText("Observation");
        QCOMPARE(matrix->model()->rowCount(), 1);
        QVERIFY(evidence->toPlainText().contains("212"));
        search->clear();
        if (package.isEmpty())
            entries->setCurrentIndex(1);
        else
            entries->setCurrentIndex(entries->findText("Run  ·  Native"));
        QVERIFY(entries->currentIndex() >= 0);
        start->click();
        QTRY_COMPARE(table->rowCount(), 3);
        table->selectRow(2);
        QVERIFY(evidence->toPlainText().contains("Freezing point verified"));
        QCOMPARE(matrix->currentIndex().data().toString(), QString("passed"));
    }
};

QTEST_MAIN(ViewTest)
#include "qt.moc"
