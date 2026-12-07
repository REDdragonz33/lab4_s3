#include "z3_v2_philosophers.h"
#include "common.h"
#include "synchronization.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>

using namespace std;

struct MealEvent {
    int philosopher;
    int round;
    bool start;
};

static void checkMeals(int count, int rounds, const vector<MealEvent>& events) {
    vector<bool> taken(count, false);
    vector<bool> eating(count, false);
    vector<int> meals(count, 0);

    for (const auto& event : events) {
        const int id = event.philosopher;
        const int round = event.round;
        const bool start = event.start;
        int right = (id + 1) % count;

        if (round != meals[id] + 1 || round > rounds ||
            (start && (eating[id] || taken[id] || taken[right])) ||
            (!start && (!eating[id] || !taken[id] || !taken[right]))) {
            throw logic_error("Нарушен порядок приёмов пищи или занята общая вилка");
        }

        eating[id] = start;
        taken[id] = start;
        taken[right] = start;
        if (!start) ++meals[id];
    }

    for (int mealCount : meals) {
        if (mealCount != rounds) throw logic_error("Неверное число приёмов пищи");
    }
}

void runPhilosophers(int count, int rounds) {
    if (count < 2 || count > 64 || rounds < 1 || rounds > 100) {
        throw invalid_argument("Допустимо от 2 до 64 философов и от 1 до 100 раундов");
    }

    vector<mutex> forks(count);
    Semaphore places(count - 1);
    vector<MealEvent> events(2 * count * rounds);
    atomic<int> next{0};

    runThreads(count, [&](int id) {
        int right = (id + 1) % count;

        for (int round = 1; round <= rounds; ++round) {
            lock_guard<Semaphore> place(places);
            lock_guard<mutex> leftFork(forks[id]);
            lock_guard<mutex> rightFork(forks[right]);

            events[next.fetch_add(1, memory_order_relaxed)] = {id, round, true};
            this_thread::sleep_for(chrono::milliseconds(1));
            events[next.fetch_add(1, memory_order_relaxed)] = {id, round, false};
        }
    });

    checkMeals(count, rounds, events);
    cout << "=== ОБЕДАЮЩИЕ ФИЛОСОФЫ: " << count << " ЧЕЛ., " << rounds << " РАУНДОВ ===\n";
    for (const auto& event : events) {
        const int id = event.philosopher;
        if (event.start) {
            cout << "Философ " << id + 1 << " ест, раунд " << event.round
                 << " (вилки " << id + 1 << " и " << (id + 1) % count + 1 << ")\n";
        } else {
            cout << "Философ " << id + 1 << " закончил, раунд " << event.round << '\n';
        }
    }

    for (int i = 0; i < count; ++i) {
        cout << "Философ " << i + 1 << ": приёмов пищи " << rounds << " из " << rounds << '\n';
    }
    cout << "Проверка владения вилками пройдена.\n";
}
