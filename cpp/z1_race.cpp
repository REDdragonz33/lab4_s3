#include "z1_race.h"
#include "common.h"
#include "synchronization.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>

using namespace std;

static const array<const char*, 6> raceNames{{
    "Mutex", "Semaphore", "Barrier", "SpinLock", "SpinWait", "Monitor"
}};

class SpinLock {
    atomic<bool> busy{false};

public:
    void lock() {
        while (busy.exchange(true, memory_order_acquire)) {
            while (busy.load(memory_order_relaxed)) {}
        }
    }

    void unlock() {
        busy.store(false, memory_order_release);
    }
};

class SpinWait {
    atomic<bool> busy{false};

public:
    void lock() {
        int attempts = 0;
        while (busy.exchange(true, memory_order_acquire)) {
            if (attempts >= 32) {
                this_thread::sleep_for(chrono::microseconds(1));
            } else if (++attempts > 16) {
                this_thread::yield();
            }
        }
    }

    void unlock() {
        busy.store(false, memory_order_release);
    }
};

class Monitor {
    mutex guard;
    condition_variable free;
    bool busy = false;

public:
    void lock() {
        unique_lock<mutex> lock(guard);
        free.wait(lock, [this] { return !busy; });
        busy = true;
    }

    void unlock() {
        {
            lock_guard<mutex> lock(guard);
            busy = false;
        }
        free.notify_one();
    }
};

Symbols makeSymbols(int workers, int rounds, int64_t seed) {
    Random random(seed);
    Symbols symbols(workers, string(rounds, ' '));

    for (auto& row : symbols) {
        for (char& symbol : row) symbol = static_cast<char>(32 + random.next(95));
    }

    return symbols;
}

vector<RaceEntry> runRace(RaceMode mode, const Symbols& symbols) {
    int workers = static_cast<int>(symbols.size());
    int rounds = static_cast<int>(symbols.front().size());
    vector<RaceEntry> entries(workers * rounds);
    int next = 0;
    atomic<int> barrierNext{0};

    mutex guard;
    Semaphore semaphore(1);
    Barrier barrier(workers);
    SpinLock spinLock;
    SpinWait spinWait;
    Monitor monitor;

    runThreads(workers, [&](int worker) {
        for (int round = 0; round < rounds; ++round) {
            RaceEntry entry{worker, round, symbols[worker][round]};

            switch (mode) {
            case RaceMode::Mutex: {
                lock_guard<mutex> lock(guard);
                entries[next++] = entry;
                break;
            }
            case RaceMode::Semaphore: {
                lock_guard<Semaphore> lock(semaphore);
                entries[next++] = entry;
                break;
            }
            case RaceMode::Barrier:
                entries[barrierNext.fetch_add(1, memory_order_relaxed)] = entry;
                barrier.wait();
                break;
            case RaceMode::SpinLock: {
                lock_guard<SpinLock> lock(spinLock);
                entries[next++] = entry;
                break;
            }
            case RaceMode::SpinWait: {
                lock_guard<SpinWait> lock(spinWait);
                entries[next++] = entry;
                break;
            }
            case RaceMode::Monitor: {
                lock_guard<Monitor> lock(monitor);
                entries[next++] = entry;
                break;
            }
            }
        }
    });

    return entries;
}

void checkRace(RaceMode mode, const Symbols& symbols, const vector<RaceEntry>& entries) {
    vector<size_t> next(symbols.size(), 0);

    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        const int worker = entry.worker;
        const int round = entry.round;

        if (worker < 0 || static_cast<size_t>(worker) >= symbols.size() ||
            next[worker] >= symbols[worker].size() || static_cast<size_t>(round) != next[worker] ||
            entry.symbol != symbols[worker][next[worker]]) {
            throw logic_error("Нарушен порядок записи или потерян символ");
        }

        if (mode == RaceMode::Barrier && static_cast<size_t>(round) != i / symbols.size()) {
            throw logic_error("Нарушен порядок раундов барьера");
        }

        ++next[worker];
    }

    for (size_t i = 0; i < symbols.size(); ++i) {
        if (next[i] != symbols[i].size()) throw logic_error("Неверное число символов");
    }
}

void checkParameters(int workers, int rounds, int maxSymbols) {
    if (workers < 1 || workers > 64 || rounds < 1 || rounds > maxSymbols / workers) {
        throw invalid_argument("Нужно от 1 до 64 потоков, не более " +
                               to_string(maxSymbols) + " символов всего");
    }
}

void printRace(int workers, int rounds, int64_t seed) {
    checkParameters(workers, rounds, 1000);
    auto symbols = makeSymbols(workers, rounds, seed);
    cout << "Потоков: " << workers << ", символов на поток: " << rounds << ", seed: " << seed << '\n';

    for (size_t i = 0; i < raceNames.size(); ++i) {
        auto mode = static_cast<RaceMode>(i);
        auto entries = runRace(mode, symbols);
        checkRace(mode, symbols, entries);

        cout << left << setw(10) << raceNames[i] << right;
        int winner = 0;
        for (const auto& entry : entries) {
            cout << ' ' << entry.worker + 1 << ":'" << entry.symbol << "'";
            if (winner == 0 && entry.round == rounds - 1) winner = entry.worker + 1;
        }
        cout << " | победитель: поток " << winner << '\n';
    }

    cout << "Проверка символов и порядка пройдена.\n";
}

void measureRace(int workers, int rounds, int repeats, int64_t seed, const string& path) {
    checkParameters(workers, rounds, 1000000);
    if (repeats < 1 || repeats > 101) throw invalid_argument("Нужно от 1 до 101 повтора");

    ofstream csv;
    if (!path.empty()) {
        csv.open(path);
        csv.exceptions(ios::failbit | ios::badbit);
        csv << "mode,median_ms,min_ms,max_ms\n" << fixed << setprecision(6);
    }

    auto symbols = makeSymbols(workers, rounds, seed);
    cout << "Потоков: " << workers << ", символов на поток: " << rounds << ", seed: " << seed << '\n';

    for (size_t i = 0; i < raceNames.size(); ++i) {
        auto mode = static_cast<RaceMode>(i);

        for (int warmup = 0; warmup < 2; ++warmup) checkRace(mode, symbols, runRace(mode, symbols));

        vector<double> times;
        times.reserve(repeats);
        for (int j = 0; j < repeats; ++j) {
            auto start = chrono::steady_clock::now();
            auto entries = runRace(mode, symbols);
            auto elapsed = chrono::steady_clock::now() - start;
            times.push_back(chrono::duration<double, milli>(elapsed).count());
            checkRace(mode, symbols, entries);
        }

        sort(times.begin(), times.end());
        double median = (times[(repeats - 1) / 2] + times[repeats / 2]) / 2;
        cout << left << setw(10) << raceNames[i] << right << fixed << setprecision(3)
             << " медиана " << median << " мс, минимум " << times.front()
             << " мс, максимум " << times.back() << " мс\n";
        if (csv.is_open()) csv << raceNames[i] << ',' << median << ',' << times.front() << ',' << times.back() << '\n';
    }

    if (csv.is_open()) csv.close();
    cout << "Проверка символов и порядка пройдена.\n";
}
