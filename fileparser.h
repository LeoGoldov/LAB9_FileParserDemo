#ifndef FILEPARSER_H
#define FILEPARSER_H

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QPair>

using WordCounts = QList<QPair<QString, qint64>>;

class FileParser : public QObject
{
    Q_OBJECT
public:
    explicit FileParser(QObject* parent = nullptr);

    // Потокобезопасные методы (только данные под мьютексом)
    void prepare();
    void cancel();
    WordCounts topWords(int limit) const;

public slots:
    void parse(const QString& path);

signals:
    void progressChanged(int percent);
    void finished(qint64 totalWords, int uniqueWords, qint64 elapsedMs);
    void errorOccurred(const QString& message);
    void cancelled();

private:
    bool stopRequested() const;
    static void mergeCounts(QHash<QString, qint64>& dest, const QHash<QString, qint64>& source);

    mutable QMutex m_mutex;
    QHash<QString, qint64> m_counts;
    bool m_cancelRequested = false;
};

#endif