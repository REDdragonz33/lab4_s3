#include "z1_race.h"
#include <benchmark/benchmark.h>

static void benchRace(benchmark::State& state, RaceMode mode) {
    const auto symbols = makeSymbols(4, 1000, 42);
    checkRace(mode, symbols, runRace(mode, symbols));

    for (auto iteration : state) {
        auto entries = runRace(mode, symbols);
        benchmark::DoNotOptimize(entries.data());
        benchmark::ClobberMemory();
    }
}

#define RACE_BENCHMARK(mode) \
    BENCHMARK_CAPTURE(benchRace, mode, RaceMode::mode)->UseRealTime()->Unit(benchmark::kMillisecond)

RACE_BENCHMARK(Mutex);
RACE_BENCHMARK(Semaphore);
RACE_BENCHMARK(Barrier);
RACE_BENCHMARK(SpinLock);
RACE_BENCHMARK(SpinWait);
RACE_BENCHMARK(Monitor);

BENCHMARK_MAIN();
