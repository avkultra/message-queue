#include "writer.h"
#include <QDebug>

CWriter::CWriter(CMessageQueue* queue, int id, int numMessages, QObject* parent)
    : QObject(parent), m_queue(queue), m_id(id), m_numMessages(numMessages)
{}

void CWriter::start()
{
    m_thread = new QThread(this);
    moveToThread(m_thread);
    connect(m_thread, &QThread::started, this, &CWriter::doWork);
    connect(m_thread, &QThread::finished, m_thread, &QThread::deleteLater);
    m_thread->start();
}

void CWriter::stop()
{
    if (m_thread && m_thread->isRunning()) {
        m_stopped = true;
        m_thread->quit();
        m_thread->wait();
    }
}

void CWriter::doWork()
{
    int priority = m_id % 10;
    for (int i = 0; i < m_numMessages && !m_stopped; ++i) {
        QString msg = QString("Writer %1 message #%2 (prio=%3)")
                          .arg(m_id).arg(i).arg(priority);
        m_queue->put(msg, priority);
        QThread::msleep(50 + m_id * 20);
    }
}
