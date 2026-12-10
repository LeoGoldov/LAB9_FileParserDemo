#include "mainwindow.h"
#include <QCloseEvent>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QVBoxLayout>
#include <QtConcurrentRun>

MainWindow::MainWindow(QWidget* parent) : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Парсер файла в отдельном потоке — QThread + moveToThread"));
    resize(760, 640);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12); root->setSpacing(8);

    auto* pathRow = new QHBoxLayout;
    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setObjectName("pathEdit");
    m_pathEdit->setPlaceholderText(QStringLiteral("Путь к текстовому файлу (>10 МБ)"));
    m_browseBtn = new QPushButton(QStringLiteral("Обзор…"), this);
    m_browseBtn->setObjectName("browseButton");
    m_genBtn = new QPushButton(QStringLiteral("Создать тестовый файл (~13 МБ)"), this);
    m_genBtn->setObjectName("generateButton");
    pathRow->addWidget(m_pathEdit, 1); pathRow->addWidget(m_browseBtn); pathRow->addWidget(m_genBtn);
    root->addLayout(pathRow);

    auto* buttons = new QHBoxLayout;
    m_startBtn = new QPushButton(QStringLiteral("Старт"), this);
    m_startBtn->setObjectName("startButton");
    m_cancelBtn = new QPushButton(QStringLiteral("Отмена"), this);
    m_cancelBtn->setObjectName("cancelButton");
    m_snapshotBtn = new QPushButton(QStringLiteral("Снимок топ-слов (QMutex)"), this);
    m_snapshotBtn->setObjectName("snapshotButton");
    buttons->addWidget(m_startBtn); buttons->addWidget(m_cancelBtn);
    buttons->addWidget(m_snapshotBtn); buttons->addStretch(); root->addLayout(buttons);

    m_progress = new QProgressBar(this);
    m_progress->setObjectName("progressBar"); m_progress->setRange(0, 100); m_progress->setValue(0);
    root->addWidget(m_progress);

    auto* probe = new QLineEdit(this);
    probe->setObjectName("probeEdit");
    probe->setPlaceholderText(QStringLiteral("Печатайте здесь во время парсинга — интерфейс не замерзает"));
    root->addWidget(probe);

    m_status = new QLabel(this); m_status->setObjectName("statusLabel"); m_status->setWordWrap(true);
    root->addWidget(m_status);

    m_result = new QPlainTextEdit(this); m_result->setObjectName("resultEdit");
    m_result->setReadOnly(true); m_result->setPlaceholderText(QStringLiteral("Топ слов появится здесь"));
    root->addWidget(m_result, 1);

    m_log = new QPlainTextEdit(this); m_log->setObjectName("eventLog"); m_log->setReadOnly(true);
    root->addWidget(m_log, 1);

    connect(m_browseBtn, &QPushButton::clicked, this, &MainWindow::browseFile);
    connect(m_genBtn, &QPushButton::clicked, this, &MainWindow::generateSample);
    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::startTask);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::cancelTask);
    connect(m_snapshotBtn, &QPushButton::clicked, this, &MainWindow::showSnapshot);

    m_thread = new QThread(this); m_thread->setObjectName("parserThread");
    m_parser = new FileParser(); m_parser->setObjectName("fileParser");
    m_parser->moveToThread(m_thread);

    connect(m_thread, &QThread::finished, m_parser.data(), &QObject::deleteLater);
    connect(this, &MainWindow::startParsing, m_parser.data(), &FileParser::parse, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::progressChanged, this, &MainWindow::onProgress, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::finished, this, &MainWindow::onFinished, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::errorOccurred, this, &MainWindow::onError, Qt::QueuedConnection);
    connect(m_parser.data(), &FileParser::cancelled, this, &MainWindow::onCancelled, Qt::QueuedConnection);
    m_thread->start();

    m_generator = new QFutureWatcher<QString>(this);
    connect(m_generator, &QFutureWatcher<QString>::finished, this, [this] {
        if (m_shutdown) return;
        m_generating = false;
        log(m_generator->result());
        updateControls();
        });

    updateControls();
    log(QStringLiteral("[GUI] GUI-поток: %1; worker перенесён в отдельный QThread.")
        .arg(reinterpret_cast<quintptr>(QThread::currentThread()), 0, 16));
}

MainWindow::~MainWindow() { shutdownThread(); }

void MainWindow::shutdownThread()
{
    if (m_shutdown) return;
    m_shutdown = true;
    log(QStringLiteral("[SHUTDOWN] cancel -> quit -> wait"));
    if (m_parser) m_parser->cancel();
    m_thread->quit(); m_thread->wait();
    m_generator->waitForFinished();
}

void MainWindow::closeEvent(QCloseEvent* event) { shutdownThread(); event->accept(); }

void MainWindow::log(const QString& message)
{
    m_log->appendPlainText(message); qDebug().noquote() << message;
}

void MainWindow::updateControls()
{
    const bool busy = m_running || m_generating || m_shutdown;
    m_pathEdit->setEnabled(!busy); m_browseBtn->setEnabled(!busy);
    m_genBtn->setEnabled(!busy); m_startBtn->setEnabled(!busy);
    m_cancelBtn->setEnabled(m_running && !m_shutdown);
    m_snapshotBtn->setEnabled(m_running && !m_shutdown);
}

void MainWindow::showTop(const WordCounts& top, const QString& title)
{
    QString text = title + '\n';
    for (const auto& item : top) text += QStringLiteral("%1 — %2\n").arg(item.first).arg(item.second);
    m_result->setPlainText(text);
}

void MainWindow::browseFile()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Выберите текстовый файл"),
        QString(), QStringLiteral("Текст/логи (*.txt *.log *.csv);;Все файлы (*)"));
    if (!path.isEmpty()) m_pathEdit->setText(path);
}

void MainWindow::generateSample()
{
    if (m_generating || m_running || m_shutdown) return;
    const QString folder = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
        .filePath("FileParserDemo");
    if (!QDir().mkpath(folder)) { log(QStringLiteral("[GEN] не удалось создать временную папку")); return; }
    const QString path = QDir(folder).filePath("sample_big.txt");
    m_pathEdit->setText(path);
    m_generating = true; updateControls();
    log(QStringLiteral("[GEN] генерация через QtConcurrent::run"));
    m_generator->setFuture(QtConcurrent::run([path]() -> QString {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return QStringLiteral("[GEN] ошибка: %1").arg(file.errorString());
        QTextStream out(&file);
        const char* words[] = { "alpha", "beta", "gamma", "delta", "omega", "sigma", "kappa", "lambda" };
        for (int i = 0; i < 300000; ++i)
            out << i << ' ' << words[i % 8] << ' ' << words[(i * 7) % 8] << ' '
            << words[(i * 3) % 8] << " log line sample text\n";
        out.flush();
        if (out.status() != QTextStream::Ok || !file.flush())
            return QStringLiteral("[GEN] ошибка записи: %1").arg(file.errorString());
        return QStringLiteral("[GEN] готово: %1 (%2 МиБ)").arg(path).arg(file.size() / 1024.0 / 1024.0, 0, 'f', 1);
        }));
}

void MainWindow::startTask()
{
    if (m_running || m_generating || m_shutdown || !m_parser) return;
    const QString path = m_pathEdit->text().trimmed();
    if (path.isEmpty()) { log(QStringLiteral("[GUI] укажите файл или создайте тестовый")); return; }
    m_parser->prepare();
    m_running = true; updateControls();
    m_progress->setValue(0); m_result->clear();
    log(QStringLiteral("[GUI] старт задачи через queued-сигнал"));
    emit startParsing(path);
}

void MainWindow::cancelTask()
{
    if (!m_running || !m_parser) return;
    m_parser->cancel();
    log(QStringLiteral("[GUI] запрошена отмена"));
}

void MainWindow::showSnapshot()
{
    if (!m_running || !m_parser) return;
    showTop(m_parser->topWords(10), QStringLiteral("Снимок во время парсинга (QMutex, топ-10):"));
    log(QStringLiteral("[GUI] снимок словаря получен под мьютексом"));
}

void MainWindow::onProgress(int percent)
{
    if (m_shutdown) return;
    m_status->setText(QStringLiteral("Парсинг: %1%").arg(percent)); m_progress->setValue(percent);
    qDebug() << "[GUI] progress" << percent << "in thread" << QThread::currentThread();
}

void MainWindow::onFinished(qint64 totalWords, int uniqueWords, qint64 elapsedMs)
{
    if (m_shutdown) return;
    m_running = false; updateControls(); m_progress->setValue(100);
    showTop(m_parser->topWords(20), QStringLiteral("Итог (топ-20):"));
    const QString text = QStringLiteral("Готово: слов %1, уникальных %2, время %3 мс")
        .arg(totalWords).arg(uniqueWords).arg(elapsedMs);
    m_status->setText(text); log(QStringLiteral("[GUI] %1").arg(text));
}

void MainWindow::onError(const QString& message)
{
    if (m_shutdown) return;
    m_running = false; updateControls(); m_progress->setValue(0);
    m_status->setText(QStringLiteral("Ошибка: %1").arg(message)); log(QStringLiteral("[GUI] ошибка: %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("Ошибка файла"), message);
}

void MainWindow::onCancelled()
{
    if (m_shutdown) return;
    m_running = false; updateControls(); m_status->setText(QStringLiteral("Отменено пользователем"));
    log(QStringLiteral("[GUI] задача отменена, интерфейс свободен"));
}