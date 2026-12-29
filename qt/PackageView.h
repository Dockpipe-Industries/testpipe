#pragma once

// Qt 6.8 uses __yield on Apple Silicon. Recent Apple Clang requires its declaration.
#if defined(__APPLE__) && defined(__aarch64__)
#include <arm_acle.h>
#endif

#include <QDialog>
#include <QJsonObject>
#include <QProcess>

class QComboBox;
class QLineEdit;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTableView;
class QStackedWidget;
class QHBoxLayout;
namespace qualification { class ResultMatrix; }

// Standalone uses a sibling CLI. Managed mode discovers entries from DockPipe.
class PackageView : public QDialog {
public:
    PackageView(QString program, QString directory, QString config,
                QString package = {}, QString archive = {}, QWidget *parent = nullptr);
    ~PackageView() override;

private:
    void populate(const QJsonObject &entries);
    void launch();
    void display(const QJsonObject &report);
    void finish(int code);
    void readOutput();
    void updateActions();
    void filterResults();
    void selectResult(int row);
    void showCell(const QModelIndex &index);
    void resetReport();

    QString program;
    QString directory;
    QString package;
    QString archive;
    QProcess process;
    QByteArray output;
    bool discovering = false;
    bool serving = false;
    bool overflow = false;
    QLineEdit *config;
    QComboBox *entries;
    QPushButton *projectToggle;
    QPushButton *start;
    QPushButton *stop;
    QLineEdit *search;
    QTableWidget *table;
    QPlainTextEdit *evidence;
    QLabel *status;
    QLabel *title;
    QLabel *summary;
    QLabel *testName;
    QLabel *targetName;
    QLabel *detail;
    QLabel *empty;
    QHBoxLayout *metrics;
    QStackedWidget *pages;
    QTableView *matrix;
    qualification::ResultMatrix *model;
    QString outcomeFilter;
};
