#ifndef LAB4_SYNCHRONIZATION_H
#define LAB4_SYNCHRONIZATION_H

#include <condition_variable>
#include <mutex>

class Semaphore {
    std::mutex mutex;
    std::condition_variable ready;
    int permits;

public:
    explicit Semaphore(int initial) : permits(initial) {}

    void lock() {
        std::unique_lock<std::mutex> lock(mutex);
        ready.wait(lock, [this] { return permits > 0; });
        --permits;
    }

    void unlock() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            ++permits;
        }
        ready.notify_one();
    }
};

class Barrier {
    std::mutex mutex;
    std::condition_variable ready;
    const int workers;
    int arrived = 0;
    unsigned generation = 0;

public:
    explicit Barrier(int count) : workers(count) {}

    void wait() {
        std::unique_lock<std::mutex> lock(mutex);
        // Номер поколения отличает завершение текущего раунда от следующего.
        const unsigned current = generation;
        if (++arrived == workers) {
            arrived = 0;
            ++generation;
            lock.unlock();
            ready.notify_all();
            return;
        }

        ready.wait(lock, [this, current] { return generation != current; });
    }
};

#endif
