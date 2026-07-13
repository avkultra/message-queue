#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QThread>
#include "messagequeue.h"
#include "writer.h"
#include "reader.h"

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

           // Создаём очередь
    CMessageQueue mq(20, 0.9, 0.1);

           // Подключаем сигналы для отладки
    QObject::connect(&mq, &CMessageQueue::hwmReached, [](){
        qDebug() << "[HWM] Очередь переполнена! Писатели приостановлены.";
    });
    QObject::connect(&mq, &CMessageQueue::lwmReached, [](){
        qDebug() << "[LWM] Очередь освободилась. Писатели возобновлены.";
    });

           // Создаём писателей и читателей
    CWriter w1(&mq, 1, 30);
    CWriter w2(&mq, 2, 30);
    CReader r1(&mq, 1);
    CReader r2(&mq, 2);

           // Запускаем все потоки
    w1.start();
    w2.start();
    r1.start();
    r2.start();

    qDebug() << "Работаем 5 секунд...";
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QThread::msleep(10);
    }

    qDebug() << "Останавливаем очередь...";
    mq.stop();

           // Останавливаем все потоки (блокирующие вызовы)
    w1.stop();
    w2.stop();
    r1.stop();
    r2.stop();

    qDebug() << "Все потоки завершены. Программа закончена.";

    return 0;
}
