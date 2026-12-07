#ifndef LAB4_COMMON_H
#define LAB4_COMMON_H

#include <cstdint>
#include <exception>
#include <future>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

inline std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");

    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

template<class Integer>
Integer readInt(const std::string& text, const char* name) {
    const std::string number = trim(text);
    if (!number.empty() && number.find_first_not_of("+-0123456789") == std::string::npos) {
        try {
            std::size_t end = 0;
            const long long value = std::stoll(number, &end);
            if (end == number.size() && value >= std::numeric_limits<Integer>::min() &&
                value <= std::numeric_limits<Integer>::max()) {
                return static_cast<Integer>(value);
            }
        } catch (const std::logic_error&) {
            // Ниже используется общее сообщение для неверного числа и переполнения.
        }
    }

    throw std::invalid_argument(std::string(name) + ": ожидается целое число");
}

// Одинаковый генератор для контрольных данных C++ и Go.
class Random {
    std::uint64_t state;

public:
    explicit Random(std::int64_t seed) : state(static_cast<std::uint64_t>(seed)) {}

    int next(int limit) {
        std::uint64_t value = (state += 0x9e3779b97f4a7c15ULL);
        value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
        value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
        return static_cast<int>((value ^ (value >> 31)) % limit);
    }
};

template<class Worker>
void runThreads(int count, Worker work) {
    std::promise<bool> start;
    auto signal = start.get_future().share();
    std::vector<std::exception_ptr> errors(count);
    std::vector<std::thread> threads;
    threads.reserve(count);

    try {
        for (int i = 0; i < count; ++i) {
            threads.emplace_back([&, i] {
                if (!signal.get()) return;

                try {
                    work(i);
                } catch (...) {
                    errors[i] = std::current_exception();
                }
            });
        }
    } catch (...) {
        start.set_value(false);
        for (auto& thread : threads) thread.join();
        throw;
    }

    start.set_value(true);
    for (auto& thread : threads) thread.join();
    for (const auto& error : errors) {
        if (error) std::rethrow_exception(error);
    }
}

#endif
