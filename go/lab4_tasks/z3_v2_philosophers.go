package lab4_tasks

import (
	"fmt"
	"sync"
	"time"
)

type mealEvent struct {
	philosopher int
	round       int
	start       bool
}

type philosophersTable struct {
	forks  []sync.Mutex
	places chan struct{}
	events chan mealEvent
}

func (table *philosophersTable) dine(id, rounds int) {
	left := id
	right := (id + 1) % len(table.forks)

	for round := 1; round <= rounds; round++ {
		table.places <- struct{}{}
		table.forks[left].Lock()
		table.forks[right].Lock()

		table.events <- mealEvent{philosopher: id, round: round, start: true}
		time.Sleep(time.Millisecond)
		table.events <- mealEvent{philosopher: id, round: round}

		table.forks[right].Unlock()
		table.forks[left].Unlock()
		<-table.places
	}
}

func (table *philosophersTable) run(rounds int) {
	var group sync.WaitGroup
	start := make(chan struct{})

	for i := range table.forks {
		group.Add(1)
		go func(id int) {
			defer group.Done()
			<-start
			table.dine(id, rounds)
		}(i)
	}

	close(start)
	group.Wait()
	close(table.events)
}

func checkMeals(count, rounds int, events []mealEvent) error {
	taken := make([]bool, count)
	eating := make([]bool, count)
	meals := make([]int, count)

	for _, event := range events {
		id := event.philosopher
		right := (id + 1) % count

		if event.round != meals[id]+1 || event.round > rounds ||
			event.start && (eating[id] || taken[id] || taken[right]) ||
			!event.start && (!eating[id] || !taken[id] || !taken[right]) {
			return fmt.Errorf("нарушен порядок приёмов пищи или занята общая вилка")
		}

		eating[id], taken[id], taken[right] = event.start, event.start, event.start
		if !event.start {
			meals[id]++
		}
	}

	for _, completed := range meals {
		if completed != rounds {
			return fmt.Errorf("неверное число приёмов пищи")
		}
	}

	return nil
}

func RunPhilosophers(count, rounds int) error {
	if count < 2 || count > 64 || rounds < 1 || rounds > 100 {
		return fmt.Errorf("допустимо от 2 до 64 философов и от 1 до 100 раундов")
	}

	table := philosophersTable{
		forks:  make([]sync.Mutex, count),
		places: make(chan struct{}, count-1),
		events: make(chan mealEvent, 2*count*rounds),
	}
	table.run(rounds)
	events := make([]mealEvent, 0, 2*count*rounds)
	for event := range table.events {
		events = append(events, event)
	}

	if err := checkMeals(count, rounds, events); err != nil {
		return err
	}

	fmt.Printf("=== ОБЕДАЮЩИЕ ФИЛОСОФЫ: %d ЧЕЛ., %d РАУНДОВ ===\n", count, rounds)
	for _, event := range events {
		if event.start {
			left := event.philosopher + 1
			right := (event.philosopher+1)%count + 1
			fmt.Printf("Философ %d ест, раунд %d (вилки %d и %d)\n", left, event.round, left, right)
		} else {
			fmt.Printf("Философ %d закончил, раунд %d\n", event.philosopher+1, event.round)
		}
	}

	for i := 0; i < count; i++ {
		fmt.Printf("Философ %d: приёмов пищи %d из %d\n", i+1, rounds, rounds)
	}
	fmt.Println("Проверка владения вилками пройдена.")

	return nil
}
