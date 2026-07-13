#include <iostream>
#include <queue>
#include <vector>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <atomic>
#include <chrono>
#include <map>
#include <memory>

// ----------------------------------------------
// Базовое сообщение (для простоты используем строку)
using CMessage = std::string;

// Тип приоритета: чем больше число, тем выше приоритет
using Priority = int;

// Колбэки для уведомлений о достижении порогов
using HwmCallback = std::function<void()>;
using LwmCallback = std::function<void()>;

// ----------------------------------------------
// Класс блокирующей очереди с приоритетами и HWM/LWM
class CMessageQueue {
public:
    // Конструктор: задаём максимальный размер очереди, коэффициенты HWM/LWM,
    // а также колбэки, которые вызываются при пересечении порогов.
    CMessageQueue(size_t max_size,
                 double hwm_ratio = 0.9,
                 double lwm_ratio = 0.1,
                 HwmCallback on_hwm = nullptr,
                 LwmCallback on_lwm = nullptr)
        : max_size_(max_size),
        hwm_(static_cast<size_t>(max_size * hwm_ratio)),
        lwm_(static_cast<size_t>(max_size * lwm_ratio)),
        on_hwm_(on_hwm),
        on_lwm_(on_lwm),
        stopped_(false),
        hwm_reached_(false) {
        // Защита от некорректных значений
        if (hwm_ > max_size_) hwm_ = max_size_;
        if (lwm_ > hwm_) lwm_ = hwm_ / 2;
    }

    // Запрещаем копирование
    CMessageQueue(const CMessageQueue&) = delete;
    CMessageQueue& operator=(const CMessageQueue&) = delete;

    // Добавление сообщения с приоритетом.
    // Если очередь заполнена до HWM, поток блокируется до тех пор,
    // пока размер не упадёт ниже LWM (если не вызван stop).
    void put(const CMessage& msg, Priority prio = 0) {
        std::unique_lock<std::mutex> lock(mtx_);
        // Ожидаем, пока не станет возможным положить сообщение
        // (очередь не остановлена и размер < max_size_,
        //  а также если достигнут HWM, ждём снижения до LWM)
        cv_put_.wait(lock, [this] {
            return stopped_.load() || (queue_.size() < max_size_ && !hwm_reached_);
        });

        if (stopped_) {
            // Если очередь остановлена, писатель должен завершиться
            return;
        }

        // Добавляем сообщение
        queue_.emplace(prio, msg);

        // Проверяем, достигнут ли HWM
        if (queue_.size() >= hwm_ && !hwm_reached_) {
            hwm_reached_ = true;
            if (on_hwm_) on_hwm_();  // уведомление о переполнении
        }

        // Сигналим одному ожидающему читателю (если есть)
        cv_get_.notify_one();
    }

    // Блокирующее получение сообщения.
    // Возвращает сообщение, либо пустую строку (если очередь остановлена).
    // Если очередь пуста и не остановлена, ждёт.
    CMessage get() {
        std::unique_lock<std::mutex> lock(mtx_);
        cv_get_.wait(lock, [this] {
            return stopped_.load() || !queue_.empty();
        });

        if (stopped_.load() && queue_.empty()) {
            // Специальное значение для остановки читателей
            return CMessage("STOPPED");
        }

        // Извлекаем сообщение с наивысшим приоритетом
        auto item = std::move(const_cast<PriorityItem&>(queue_.top()));
        queue_.pop();

        size_t new_size = queue_.size();

        // Если был достигнут HWM и размер упал ниже LWM, снимаем флаг и уведомляем писателей
        if (hwm_reached_ && new_size <= lwm_) {
            hwm_reached_ = false;
            if (on_lwm_) on_lwm_();  // уведомление о восстановлении
            cv_put_.notify_all();    // пробуждаем всех писателей
        }

        return std::move(item.msg);
    }

    // Остановка очереди: все ожидающие потоки пробуждаются.
    // Дальнейшие вызовы put будут игнорироваться, get будет возвращать "STOPPED".
    void stop() {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            stopped_ = true;
        }
        cv_get_.notify_all();
        cv_put_.notify_all();
    }

    // Проверка, остановлена ли очередь
    bool is_stopped() const {
        return stopped_.load();
    }

    // Текущий размер очереди (только для отладки)
    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return queue_.size();
    }

private:
    // Внутренний элемент очереди: приоритет и сообщение
    struct PriorityItem {
        Priority prio;
        CMessage msg;

        // Конструктор для emplace
        PriorityItem(Priority p, const CMessage& m) : prio(p), msg(m) {}

        // Для std::priority_queue: меньший приоритет – ниже в очереди,
        // поэтому переопределяем operator< так, чтобы "больший" приоритет был выше.
        bool operator<(const PriorityItem& other) const {
            return prio < other.prio;  // так как priority_queue выдаёт "наибольший" по operator<
        }
    };

    mutable std::mutex mtx_;
    std::condition_variable cv_get_;   // для читателей
    std::condition_variable cv_put_;   // для писателей

    std::priority_queue<PriorityItem> queue_;

    size_t max_size_;
    size_t hwm_;   // High Water Mark
    size_t lwm_;   // Low Water Mark

    HwmCallback on_hwm_;
    LwmCallback on_lwm_;

    std::atomic<bool> stopped_;
    bool hwm_reached_;   // защищается mtx_
};

// ----------------------------------------------
// Класс-писатель: генерирует сообщения и помещает их в очередь
class CWriter {
public:
    CWriter(CMessageQueue& queue, int id, int num_messages = 20)
        : queue_(queue), id_(id), num_messages_(num_messages), stopped_(false) {}

    // Запуск писателя в отдельном потоке
    void start() {
        thread_ = std::thread(&CWriter::run, this);
    }

    // Остановка писателя (блокирующая, дожидается завершения)
    void stop() {
        if (thread_.joinable()) {
            stopped_ = true;
            thread_.join();
        }
    }

private:
    void run() {
        int priority = id_ % 10;  // приоритет зависит от id
        for (int i = 0; i < num_messages_ && !stopped_; ++i) {
            std::string msg = "Writer " + std::to_string(id_) +
                              " message #" + std::to_string(i) +
                              " (prio=" + std::to_string(priority) + ")";
            queue_.put(msg, priority);
            std::this_thread::sleep_for(std::chrono::milliseconds(50 + id_ * 20));
        }
        // После завершения генерации можно остановить очередь, но это делает main
    }

    CMessageQueue& queue_;
    int id_;
    int num_messages_;
    std::thread thread_;
    std::atomic<bool> stopped_;
};

// ----------------------------------------------
// Класс-читатель: получает сообщения и обрабатывает их
class Reader {
public:
    Reader(CMessageQueue& queue, int id)
        : queue_(queue), id_(id), stopped_(false) {}

    void start() {
        thread_ = std::thread(&Reader::run, this);
    }

    void stop() {
        if (thread_.joinable()) {
            stopped_ = true;
            thread_.join();
        }
    }

private:
    void run() {
        while (!stopped_) {
            CMessage msg = queue_.get();
            if (msg == "STOPPED") {
                std::cout << "Reader " << id_ << " received STOP signal.\n";
                break;
            }
            handle_message(msg);
        }
    }

    void handle_message(const CMessage& msg) {
        std::cout << "Reader " << id_ << " got: " << msg << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    CMessageQueue& queue_;
    int id_;
    std::thread thread_;
    std::atomic<bool> stopped_;
};

// ----------------------------------------------
// Демонстрационное приложение (main)
int main() {
    // Создаём очередь с максимальным размером 20, HWM=90% (18), LWM=10% (2)
    // Колбэки для вывода уведомлений
    auto on_hwm = []() {
        std::cout << "[HWM] Очередь переполнена! Писатели приостановлены.\n";
    };
    auto on_lwm = []() {
        std::cout << "[LWM] Очередь освободилась. Писатели возобновлены.\n";
    };

    CMessageQueue mq(20, 0.9, 0.1, on_hwm, on_lwm);

    // Создаём двух писателей
    CWriter w1(mq, 1, 30);
    CWriter w2(mq, 2, 30);

    // Создаём двух читателей
    Reader r1(mq, 1);
    Reader r2(mq, 2);

    // Запускаем все потоки
    w1.start();
    w2.start();
    r1.start();
    r2.start();

    // Даём поработать некоторое время (например, 5 секунд)
    std::cout << "Работаем 5 секунд...\n";
    std::this_thread::sleep_for(std::chrono::seconds(5));

    // Останавливаем очередь – все писатели перестанут добавлять,
    // а читатели получат STOPPED и завершатся
    std::cout << "Останавливаем очередь...\n";
    mq.stop();

    // Ожидаем завершения всех потоков
    w1.stop();
    w2.stop();
    r1.stop();
    r2.stop();

    std::cout << "Все потоки завершены. Программа закончена.\n";
    return 0;
}
