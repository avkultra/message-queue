#ifndef READER_H
#define READER_H

#include <QObject>
#include <QThread>
#include "messagequeue.h"

class CReader : public QObject
{
    Q_OBJECT
  public:
    explicit CReader(CMessageQueue* queue, int id, QObject* parent = nullptr);
    ~CReader() = default;

    void start();
    void stop();

  private slots:
    void doWork();

  private:
    void handleMessage(const CMessageQueue::Message& msg);

    CMessageQueue* m_queue;
    int m_id;
    QThread* m_thread = nullptr;
    bool m_stopped = false;
};

#endif // READER_H
