package main

import (
	"bufio"
	"errors"
	"flag"
	"fmt"
	"os"
	"strconv"
	"strings"

	"lab4_go/lab4_tasks"
)

func printHelp() {
	fmt.Println("=== ДОСТУПНЫЕ КОМАНДЫ (LAB 4) ===")
	fmt.Println("RACE <workers> <rounds> <seed>")
	fmt.Println("RACE_TIME <workers> <rounds> <repeats> <seed> [csv]")
	fmt.Println("EGE_FILE <csv> <size> <workers>")
	fmt.Println("EGE_GENERATE <size> <workers> <seed>")
	fmt.Println("PHILOSOPHERS <count> <rounds>")
	fmt.Println("HELP")
	fmt.Println("EXIT")
}

func readInt(value string, name string) (int, error) {
	number, err := strconv.Atoi(value)
	if err != nil {
		return 0, fmt.Errorf("%s должно быть целым числом", name)
	}

	return number, nil
}

func dispatch(line string) error {
	args := strings.Fields(line)
	if len(args) == 0 || strings.HasPrefix(args[0], "#") {
		return nil
	}

	switch strings.ToUpper(args[0]) {
	case "HELP":
		printHelp()
	case "RACE", "RACE_TIME":
		return dispatchRace(args)

	case "EGE_FILE":
		if len(args) < 4 {
			return fmt.Errorf("ожидается EGE_FILE <csv> <size> <workers>")
		}

		path := strings.TrimSpace(strings.TrimPrefix(strings.TrimSpace(line), args[0]))
		path = strings.TrimSpace(strings.TrimSuffix(path, args[len(args)-1]))
		path = strings.TrimSpace(strings.TrimSuffix(path, args[len(args)-2]))
		size, err := readInt(args[len(args)-2], "Размер массива")
		if err != nil {
			return err
		}

		workers, err := readInt(args[len(args)-1], "Число горутин")
		if err != nil {
			return err
		}

		return lab4_tasks.EgeFile(path, size, workers)

	case "EGE_GENERATE":
		if len(args) != 4 {
			return fmt.Errorf("ожидается EGE_GENERATE <size> <workers> <seed>")
		}

		size, err := readInt(args[1], "Размер массива")
		if err != nil {
			return err
		}

		workers, err := readInt(args[2], "Число горутин")
		if err != nil {
			return err
		}

		seed, err := strconv.ParseInt(args[3], 10, 64)
		if err != nil {
			return fmt.Errorf("требуется целочисленный seed")
		}

		return lab4_tasks.EgeGenerate(size, workers, seed)

	case "PHILOSOPHERS":
		if len(args) != 3 {
			return fmt.Errorf("ожидается PHILOSOPHERS <count> <rounds>")
		}

		count, err := readInt(args[1], "Число философов")
		if err != nil {
			return err
		}

		rounds, err := readInt(args[2], "Число раундов")
		if err != nil {
			return err
		}

		return lab4_tasks.RunPhilosophers(count, rounds)

	default:
		return fmt.Errorf("неизвестная команда %q. См. HELP", args[0])
	}

	return nil
}

func dispatchRace(args []string) error {
	show := strings.EqualFold(args[0], "RACE")
	if show && len(args) != 4 || !show && len(args) != 5 && len(args) != 6 {
		return fmt.Errorf("неверное число аргументов %s. См. HELP", args[0])
	}

	workers, err := readInt(args[1], "Число горутин")
	if err != nil {
		return err
	}

	rounds, err := readInt(args[2], "Число раундов")
	if err != nil {
		return err
	}

	if show {
		seed, err := strconv.ParseInt(args[3], 10, 64)
		if err != nil {
			return errors.New("требуется целочисленный seed")
		}
		return lab4_tasks.PrintRace(workers, rounds, seed)
	}

	repeats, err := readInt(args[3], "Число повторов")
	if err != nil {
		return err
	}

	seed, err := strconv.ParseInt(args[4], 10, 64)
	if err != nil {
		return errors.New("требуется целочисленный seed")
	}

	path := ""
	if len(args) == 6 {
		path = args[5]
	}
	return lab4_tasks.MeasureRace(workers, rounds, repeats, seed, path)
}

func run() error {
	file := flag.String("file", "", "файл с командами")
	query := flag.String("query", "", "одна команда")
	flag.Parse()

	if flag.NArg() > 0 || (*file != "" && *query != "") {
		return errors.New("задайте один из параметров --file или --query")
	}

	if *query != "" {
		return dispatch(*query)
	}

	input := os.Stdin
	if *file != "" {
		var err error
		input, err = os.Open(*file)
		if err != nil {
			return err
		}
		defer input.Close()
	} else {
		printHelp()
	}

	scanner := bufio.NewScanner(input)
	for line := 1; scanner.Scan(); line++ {
		command := scanner.Text()
		if strings.EqualFold(strings.TrimSpace(command), "EXIT") {
			return nil
		}

		if err := dispatch(command); err != nil {
			if *file != "" {
				return fmt.Errorf("%s, строка %d: %w", *file, line, err)
			}
			fmt.Fprintln(os.Stderr, "Ошибка:", err)
		}
	}

	return scanner.Err()
}

func main() {
	if err := run(); err != nil {
		fmt.Fprintln(os.Stderr, "Ошибка:", err)
		os.Exit(1)
	}
}
