#ifndef MESSAGEQUEUE_H
#define MESSAGEQUEUE_H

#include <QObject>
#include <QMutex>
#include <QWaitCondition>
#include <QMap>
#include <QQueue>
#include <QString>

class CMessageQueue : public QObject
{
    Q_OBJECT
  public:
    using Message = QString;

    explicit CMessageQueue(size_t maxSize,
                          double hwmRatio = 0.9,
                          double lwmRatio = 0.1,
                          QObject* parent = nullptr);
    ~CMessageQueue() = default;

           // Запрет копирования
    CMessageQueue(const CMessageQueue&) = delete;
    CMessageQueue& operator=(const CMessageQueue&) = delete;

    void put(const Message& msg, int priority = 0);
    Message get();

    void stop();
    bool isStopped() const;
    size_t size() const;

  signals:
    void hwmReached();
    void lwmReached();

  private:
    size_t sizeLocked() const;

    mutable QMutex m_mutex;
    QWaitCondition m_getCond;
    QWaitCondition m_putCond;

    QMap<int, QQueue<Message>> m_queue;
    size_t m_currentSize = 0;
    const size_t m_maxSize;
    size_t m_hwm;
    size_t m_lwm;
    bool m_hwmReached = false;
    bool m_stopped = false;
};

#endif // MESSAGEQUEUE_H
