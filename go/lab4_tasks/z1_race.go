package lab4_tasks

import (
	"encoding/csv"
	"fmt"
	"os"
	"runtime"
	"slices"
	"strconv"
	"sync"
	"sync/atomic"
	"time"
)

type raceMode int

const (
	raceMutex raceMode = iota
	raceSemaphore
	raceBarrier
	raceSpinLock
	raceSpinWait
	raceMonitor
)

var raceNames = [...]string{"Mutex", "Semaphore", "Barrier", "SpinLock", "SpinWait", "Monitor"}

type raceEntry struct {
	worker int
	round  int
	symbol byte
}

type barrier struct {
	changed    *sync.Cond
	workers    int
	arrived    int
	generation int
}

func (b *barrier) wait() {
	b.changed.L.Lock()
	generation := b.generation
	b.arrived++

	if b.arrived == b.workers {
		b.arrived = 0
		b.generation++
		b.changed.Broadcast()
	} else {
		for generation == b.generation {
			b.changed.Wait()
		}
	}

	b.changed.L.Unlock()
}

type monitor struct {
	free *sync.Cond
	busy bool
}

func (m *monitor) lock() {
	m.free.L.Lock()
	for m.busy {
		m.free.Wait()
	}
	m.busy = true
	m.free.L.Unlock()
}

func (m *monitor) unlock() {
	m.free.L.Lock()
	m.busy = false
	m.free.Signal()
	m.free.L.Unlock()
}

func makeSymbols(workers, rounds int, seed int64) [][]byte {
	random := random{state: uint64(seed)}
	symbols := make([][]byte, workers)

	for i := range symbols {
		symbols[i] = make([]byte, rounds)
		for j := range symbols[i] {
			symbols[i][j] = byte(32 + random.next(95))
		}
	}

	return symbols
}

func runRace(mode raceMode, symbols [][]byte) []raceEntry {
	workers := len(symbols)
	rounds := len(symbols[0])
	entries := make([]raceEntry, workers*rounds)
	next := 0
	var barrierNext atomic.Int32
	var guard sync.Mutex
	var spinLock, spinWait atomic.Bool
	semaphore := make(chan struct{}, 1)
	phase := barrier{changed: sync.NewCond(&sync.Mutex{}), workers: workers}
	gate := monitor{free: sync.NewCond(&sync.Mutex{})}

	var group sync.WaitGroup
	start := make(chan struct{})
	for worker := range symbols {
		group.Add(1)
		go func(worker int) {
			defer group.Done()
			<-start

			for round, symbol := range symbols[worker] {
				entry := raceEntry{worker: worker, round: round, symbol: symbol}
				switch mode {
				case raceMutex:
					guard.Lock()
					entries[next] = entry
					next++
					guard.Unlock()

				case raceSemaphore:
					semaphore <- struct{}{}
					entries[next] = entry
					next++
					<-semaphore

				case raceBarrier:
					index := barrierNext.Add(1) - 1
					entries[index] = entry
					phase.wait()

				case raceSpinLock:
					for spinLock.Swap(true) {
						for spinLock.Load() {
						}
					}
					entries[next] = entry
					next++
					spinLock.Store(false)

				case raceSpinWait:
					attempts := 0
					for spinWait.Swap(true) {
						if attempts >= 32 {
							time.Sleep(time.Microsecond)
						} else {
							attempts++
							if attempts > 16 {
								runtime.Gosched()
							}
						}
					}
					entries[next] = entry
					next++
					spinWait.Store(false)

				case raceMonitor:
					gate.lock()
					entries[next] = entry
					next++
					gate.unlock()
				}
			}
		}(worker)
	}

	close(start)
	group.Wait()
	return entries
}

func checkRace(mode raceMode, symbols [][]byte, entries []raceEntry) error {
	next := make([]int, len(symbols))

	for index, entry := range entries {
		worker := entry.worker
		if worker < 0 || worker >= len(symbols) || next[worker] >= len(symbols[worker]) ||
			entry.round != next[worker] || entry.symbol != symbols[worker][next[worker]] {
			return fmt.Errorf("нарушен порядок записи или потерян символ")
		}

		if mode == raceBarrier && entry.round != index/len(symbols) {
			return fmt.Errorf("нарушен порядок раундов барьера")
		}
		next[worker]++
	}

	for i := range symbols {
		if next[i] != len(symbols[i]) {
			return fmt.Errorf("неверное число символов")
		}
	}

	return nil
}

func checkRaceParameters(workers, rounds, maxSymbols int) error {
	if workers < 1 || workers > 64 || rounds < 1 || rounds > maxSymbols/workers {
		return fmt.Errorf("нужно от 1 до 64 горутин, не более %d символов всего", maxSymbols)
	}

	return nil
}

func PrintRace(workers, rounds int, seed int64) error {
	if err := checkRaceParameters(workers, rounds, 1000); err != nil {
		return err
	}

	symbols := makeSymbols(workers, rounds, seed)
	fmt.Printf("Горутин: %d, символов на горутину: %d, seed: %d\n", workers, rounds, seed)

	for index, name := range raceNames {
		mode := raceMode(index)
		entries := runRace(mode, symbols)
		if err := checkRace(mode, symbols, entries); err != nil {
			return err
		}

		fmt.Printf("%-10s", name)
		winner := 0
		for _, entry := range entries {
			fmt.Printf(" %d:'%c'", entry.worker+1, entry.symbol)
			if winner == 0 && entry.round == rounds-1 {
				winner = entry.worker + 1
			}
		}
		fmt.Printf(" | победитель: горутина %d\n", winner)
	}

	fmt.Println("Проверка символов и порядка пройдена.")
	return nil
}

func MeasureRace(workers, rounds, repeats int, seed int64, path string) error {
	if err := checkRaceParameters(workers, rounds, 1000000); err != nil {
		return err
	}

	if repeats < 1 || repeats > 101 {
		return fmt.Errorf("нужно от 1 до 101 повтора")
	}

	symbols := makeSymbols(workers, rounds, seed)
	fmt.Printf("Горутин: %d, символов на горутину: %d, seed: %d\n", workers, rounds, seed)
	rows := [][]string{{"mode", "median_ms", "min_ms", "max_ms"}}

	for index, name := range raceNames {
		mode := raceMode(index)
		for i := 0; i < 2; i++ {
			if err := checkRace(mode, symbols, runRace(mode, symbols)); err != nil {
				return err
			}
		}

		times := make([]float64, repeats)
		for i := range times {
			start := time.Now()
			entries := runRace(mode, symbols)
			times[i] = float64(time.Since(start).Nanoseconds()) / 1e6
			if err := checkRace(mode, symbols, entries); err != nil {
				return err
			}
		}

		slices.Sort(times)
		median := (times[(repeats-1)/2] + times[repeats/2]) / 2
		minTime, maxTime := times[0], times[len(times)-1]
		fmt.Printf("%-10s медиана %.3f мс, минимум %.3f мс, максимум %.3f мс\n", name, median, minTime, maxTime)
		rows = append(rows, []string{
			name, strconv.FormatFloat(median, 'f', 6, 64),
			strconv.FormatFloat(minTime, 'f', 6, 64), strconv.FormatFloat(maxTime, 'f', 6, 64),
		})
	}

	if path != "" {
		file, err := os.Create(path)
		if err != nil {
			return err
		}

		err = csv.NewWriter(file).WriteAll(rows)
		closeErr := file.Close()
		if err != nil {
			return err
		}
		if closeErr != nil {
			return closeErr
		}
	}

	fmt.Println("Проверка символов и порядка пройдена.")
	return nil
}
