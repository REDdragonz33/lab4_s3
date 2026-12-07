#ifndef LAB4_Z1_RACE_H
#define LAB4_Z1_RACE_H

#include <cstdint>
#include <string>
#include <vector>

enum class RaceMode { Mutex, Semaphore, Barrier, SpinLock, SpinWait, Monitor };

struct RaceEntry {
    int worker;
    int round;
    char symbol;
};

using Symbols = std::vector<std::string>;

Symbols makeSymbols(int workers, int rounds, std::int64_t seed);
std::vector<RaceEntry> runRace(RaceMode mode, const Symbols& symbols);
void checkRace(RaceMode mode, const Symbols& symbols, const std::vector<RaceEntry>& entries);
void printRace(int workers, int rounds, std::int64_t seed);
void measureRace(int workers, int rounds, int repeats, std::int64_t seed, const std::string& path);

#endif
