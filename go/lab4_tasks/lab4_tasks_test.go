package lab4_tasks

import (
	"slices"
	"sync"
	"testing"
	"time"
)

func TestEgeTopSchools(t *testing.T) {
	students, err := readStudents("../../data/ege.csv", 9)
	if err != nil {
		t.Fatal(err)
	}

	want := []SchoolResult{{School: 7, Count: 2}, {School: 12, Count: 2}, {School: 18, Count: 1}}
	if got := topSchools(countSchools(students)); !slices.Equal(got, want) {
		t.Fatalf("sequential: got %v, want %v", got, want)
	}

	for _, workers := range []int{1, 4, 12} {
		if got := findSchoolsParallel(students, workers); !slices.Equal(got, want) {
			t.Fatalf("%d workers: got %v, want %v", workers, got, want)
		}
	}

	if got := findSchoolsParallel(nil, 4); len(got) != 0 {
		t.Fatalf("empty input: got %v", got)
	}

	if _, err := readStudents("../../data/ege.csv", 8); err == nil {
		t.Fatal("accepted an incorrect record count")
	}
}

func TestPhilosophers(t *testing.T) {
	const rounds = 4

	for _, count := range []int{2, 5, 11} {
		table := philosophersTable{
			forks:  make([]sync.Mutex, count),
			places: make(chan struct{}, count-1),
			events: make(chan mealEvent, 2*count*rounds),
		}

		done := make(chan struct{})
		go func() {
			table.run(rounds)
			close(done)
		}()

		select {
		case <-done:
		case <-time.After(5 * time.Second):
			t.Fatalf("%d philosophers: did not finish in time", count)
		}

		events := make([]mealEvent, 0, 2*count*rounds)
		for event := range table.events {
			events = append(events, event)
		}
		if err := checkMeals(count, rounds, events); err != nil {
			t.Fatalf("%d philosophers: %v", count, err)
		}
	}
}

func TestRaceModes(t *testing.T) {
	for _, workers := range []int{1, 4, 11} {
		symbols := makeSymbols(workers, 30, 42)

		for index, name := range raceNames {
			mode := raceMode(index)
			if err := checkRace(mode, symbols, runRace(mode, symbols)); err != nil {
				t.Fatalf("%s, %d workers: %v", name, workers, err)
			}
		}
	}
}

func BenchmarkRace(b *testing.B) {
	symbols := makeSymbols(4, 1000, 42)
	for index, name := range raceNames {
		mode := raceMode(index)
		b.Run(name, func(b *testing.B) {
			if err := checkRace(mode, symbols, runRace(mode, symbols)); err != nil {
				b.Fatal(err)
			}
			b.ResetTimer()

			for i := 0; i < b.N; i++ {
				runRace(mode, symbols)
			}
		})
	}
}
