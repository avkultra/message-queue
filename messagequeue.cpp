#include "messagequeue.h"

CMessageQueue::CMessageQueue(size_t maxSize, double hwmRatio, double lwmRatio, QObject* parent)
    : QObject(parent),
    m_maxSize(maxSize),
    m_hwm(static_cast<size_t>(maxSize * hwmRatio)),
    m_lwm(static_cast<size_t>(maxSize * lwmRatio))
{
    if (m_hwm > m_maxSize) m_hwm = m_maxSize;
    if (m_lwm > m_hwm) m_lwm = m_hwm / 2;
}

void CMessageQueue::put(const Message& msg, int priority)
{
    QMutexLocker locker(&m_mutex);
    while (!m_stopped && (sizeLocked() >= m_maxSize || (m_hwmReached && sizeLocked() >= m_hwm))) {
        m_putCond.wait(&m_mutex);
    }
    if (m_stopped)
        return;

    m_queue[priority].enqueue(msg);
    ++m_currentSize;

    if (m_currentSize >= m_hwm && !m_hwmReached) {
        m_hwmReached = true;
        emit hwmReached();
    }

    m_getCond.wakeOne();
}

CMessageQueue::Message CMessageQueue::get()
{
    QMutexLocker locker(&m_mutex);
    while (!m_stopped && m_currentSize == 0) {
        m_getCond.wait(&m_mutex);
    }
    if (m_stopped && m_currentSize == 0) {
        return Message(); // пустая строка – сигнал остановки
    }

    auto it = m_queue.end();
    --it;
    Message msg = it->dequeue();
    if (it->isEmpty()) {
        m_queue.erase(it);
    }
    --m_currentSize;

    if (m_hwmReached && m_currentSize <= m_lwm) {
        m_hwmReached = false;
        emit lwmReached();
        m_putCond.wakeAll();
    }

    return msg;
}

void CMessageQueue::stop()
{
    {
        QMutexLocker locker(&m_mutex);
        m_stopped = true;
    }
    m_getCond.wakeAll();
    m_putCond.wakeAll();
}

bool CMessageQueue::isStopped() const
{
    return m_stopped;
}

size_t CMessageQueue::size() const
{
    QMutexLocker locker(&m_mutex);
    return m_currentSize;
}

size_t CMessageQueue::sizeLocked() const
{
    return m_currentSize;
}
