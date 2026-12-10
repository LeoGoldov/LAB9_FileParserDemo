#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QFutureWatcher>
#include <QPointer>
#include <QWidget>
#include "fileparser.h"

class QThread;
class QLineEdit;
class QPushButton;
class QProgressBar;
class QPlainTextEdit;
class QLabel;
class QCloseEvent;

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

signals:
    void startParsing(const QString& path);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void browseFile();
    void generateSample();
    void startTask();
    void cancelTask();
    void showSnapshot();
    void onProgress(int percent);
    void onFinished(qint64 totalWords, int uniqueWords, qint64 elapsedMs);
    void onError(const QString& message);
    void onCancelled();

private:
    void shutdownThread();
    void updateControls();
    void log(const QString& message);
    void showTop(const WordCounts& top, const QString& title);

    QThread* m_thread;
    QPointer<FileParser> m_parser;
    QFutureWatcher<QString>* m_generator;

    QLineEdit* m_pathEdit;
    QPushButton* m_browseBtn;
    QPushButton* m_genBtn;
    QPushButton* m_startBtn;
    QPushButton* m_cancelBtn;
    QPushButton* m_snapshotBtn;
    QProgressBar* m_progress;
    QLabel* m_status;
    QPlainTextEdit* m_result;
    QPlainTextEdit* m_log;

    bool m_running = false;
    bool m_generating = false;
    bool m_shutdown = false;
};

#endif