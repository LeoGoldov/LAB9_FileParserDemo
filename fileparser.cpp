#include "fileparser.h"
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QThread>
#include <algorithm>

FileParser::FileParser(QObject* parent) : QObject(parent)
{
    qDebug() << "[WORKER] created in thread" << QThread::currentThread();
}

void FileParser::prepare()
{
    QMutexLocker locker(&m_mutex);
    m_counts.clear();
    m_cancelRequested = false;
}

void FileParser::cancel()
{
    {
        QMutexLocker locker(&m_mutex);
        m_cancelRequested = true;
    }
    qDebug() << "[WORKER] cancel requested from thread" << QThread::currentThread();
}

bool FileParser::stopRequested() const
{
    QMutexLocker locker(&m_mutex);
    return m_cancelRequested;
}

void FileParser::mergeCounts(QHash<QString, qint64>& dest, const QHash<QString, qint64>& source)
{
    for (auto it = source.cbegin(); it != source.cend(); ++it)
        dest[it.key()] += it.value();
}

WordCounts FileParser::topWords(int limit) const
{
    WordCounts snapshot;
    {
        QMutexLocker locker(&m_mutex);
        snapshot.reserve(m_counts.size());
        for (auto it = m_counts.cbegin(); it != m_counts.cend(); ++it)
            snapshot.append(qMakePair(it.key(), it.value()));
    }
    std::sort(snapshot.begin(), snapshot.end(), [](const auto& a, const auto& b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
        });
    if (snapshot.size() > qMax(0, limit))
        snapshot.resize(qMax(0, limit));
    return snapshot;
}

void FileParser::parse(const QString& path)
{
    qDebug() << "[WORKER] parse in thread" << QThread::currentThread() << "file:" << path;

    if (stopRequested()) { emit cancelled(); return; }

    const QFileInfo info(path);
    if (!info.exists()) {
        emit errorOccurred(QStringLiteral("Файл не найден: %1").arg(path)); return;
    }
    if (!info.isFile()) {
        emit errorOccurred(QStringLiteral("Указанный путь не является файлом: %1").arg(path)); return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        emit errorOccurred(QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString())); return;
    }

    const qint64 total = file.size();
    if (!total) { emit errorOccurred(QStringLiteral("Файл пуст: %1").arg(path)); return; }

    QElapsedTimer timer; timer.start();
    const QRegularExpression words(QStringLiteral("[\\p{L}\\p{N}]+"));
    QHash<QString, qint64> local;
    qint64 totalWords = 0, readBytes = 0, lines = 0;
    int lastPercent = 0;

    emit progressChanged(0);

    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        if (file.error() != QFileDevice::NoError) {
            emit errorOccurred(QStringLiteral("Ошибка чтения: %1").arg(file.errorString())); return;
        }
        readBytes += line.size();

        auto match = words.globalMatch(QString::fromUtf8(line).toLower());
        bool stop = false;
        while (match.hasNext()) {
            ++local[match.next().captured()];
            ++totalWords;
            if (totalWords % 4096 == 0 && stopRequested()) { stop = true; break; }
        }

        if (++lines % 512 == 0 || stop) {
            QMutexLocker locker(&m_mutex);
            mergeCounts(m_counts, local); local.clear();
            stop = stop || m_cancelRequested;
        }

        if (stop) {
            qDebug() << "[WORKER] cancelled at" << lastPercent << "%";
            emit cancelled(); return;
        }

        const int percent = qMin(99, static_cast<int>(readBytes * 100 / total));
        if (percent != lastPercent) { lastPercent = percent; emit progressChanged(percent); }
    }

    int unique;
    bool stop;
    {
        QMutexLocker locker(&m_mutex);
        mergeCounts(m_counts, local);
        unique = static_cast<int>(m_counts.size());
        stop = m_cancelRequested;
    }

    if (stop) { emit cancelled(); return; }

    qDebug() << "[WORKER] finished words:" << totalWords << "unique:" << unique << "ms:" << timer.elapsed();
    emit progressChanged(100);
    emit finished(totalWords, unique, timer.elapsed());
}