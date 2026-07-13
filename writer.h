#ifndef WRITER_H
#define WRITER_H

#include <QObject>
#include <QThread>
#include "messagequeue.h"

class CWriter : public QObject
{
    Q_OBJECT
  public:
    explicit CWriter(CMessageQueue* queue, int id, int numMessages = 20, QObject* parent = nullptr);
    ~CWriter() = default;

    void start();
    void stop();

  private slots:
    void doWork();

  private:
    CMessageQueue* m_queue;
    int m_id;
    int m_numMessages;
    QThread* m_thread = nullptr;
    bool m_stopped = false;
};

#endif // WRITER_H
