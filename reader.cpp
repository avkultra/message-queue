#include "reader.h"
#include <QDebug>

CReader::CReader(CMessageQueue* queue, int id, QObject* parent)
    : QObject(parent), m_queue(queue), m_id(id)
{}

void CReader::start()
{
    m_thread = new QThread(this);
    moveToThread(m_thread);
    connect(m_thread, &QThread::started, this, &CReader::doWork);
    connect(m_thread, &QThread::finished, m_thread, &QThread::deleteLater);
    m_thread->start();
}

void CReader::stop()
{
    if (m_thread && m_thread->isRunning()) {
        m_stopped = true;
        m_thread->quit();
        m_thread->wait();
    }
}

void CReader::doWork()
{
    while (!m_stopped) {
        CMessageQueue::Message msg = m_queue->get();
        if (msg.isEmpty()) {
            qDebug() << "Reader" << m_id << "received STOP signal.";
            break;
        }
        handleMessage(msg);
    }
}

void CReader::handleMessage(const CMessageQueue::Message& msg)
{
    qDebug() << "Reader" << m_id << "got:" << msg;
    QThread::msleep(100);
}
