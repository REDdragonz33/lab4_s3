package lab4_tasks

import (
	"encoding/csv"
	"fmt"
	"io"
	"os"
	"slices"
	"sort"
	"strconv"
	"strings"
	"sync"
	"time"
)

type Exam struct {
	Subject string
	Score   int
}

type Student struct {
	Name   string
	Age    int
	School int
	Exams  []Exam
}

type SchoolResult struct {
	School int
	Count  int
}

func readStudents(path string, size int) ([]Student, error) {
	file, err := os.Open(path)
	if err != nil {
		return nil, err
	}
	defer file.Close()

	reader := csv.NewReader(file)
	reader.Comma = ';'
	reader.FieldsPerRecord = -1
	reader.TrimLeadingSpace = true

	students := make([]Student, 0, size)
	for {
		row, err := reader.Read()
		if err == io.EOF {
			break
		}

		if err != nil {
			return nil, err
		}

		line, _ := reader.FieldPos(0)
		if len(students) == size {
			return nil, fmt.Errorf("ожидалось %d записей, найдена лишняя запись в строке %d", size, line)
		}

		if len(row) < 3 {
			return nil, fmt.Errorf("строка %d: ожидаются ФИО, возраст и номер школы", line)
		}

		name := strings.TrimSpace(row[0])
		age, ageErr := strconv.Atoi(strings.TrimSpace(row[1]))
		school, schoolErr := strconv.Atoi(strings.TrimSpace(row[2]))
		if name == "" || ageErr != nil || age < 1 || schoolErr != nil || school < 1 {
			return nil, fmt.Errorf("строка %d: неверные данные школьника", line)
		}

		student := Student{Name: name, Age: age, School: school, Exams: make([]Exam, 0, len(row)-3)}
		for _, result := range row[3:] {
			subject, value, ok := strings.Cut(result, "=")
			subject = strings.TrimSpace(subject)
			score, scoreErr := strconv.Atoi(strings.TrimSpace(value))
			if !ok || subject == "" || scoreErr != nil || score < 0 || score > 100 {
				return nil, fmt.Errorf("строка %d: неверный результат %q", line, result)
			}

			student.Exams = append(student.Exams, Exam{Subject: subject, Score: score})
		}

		students = append(students, student)
	}

	if len(students) != size {
		return nil, fmt.Errorf("ожидалось %d записей, прочитано %d", size, len(students))
	}

	return students, nil
}

func generateStudents(size int, seed int64) []Student {
	random := random{state: uint64(seed)}
	subjects := []string{"Математика", "Русский язык", "Информатика"}
	students := make([]Student, size)
	exams := make([]Exam, size*len(subjects))

	for i := range students {
		start := i * len(subjects)
		results := exams[start : start+len(subjects)]

		for j, subject := range subjects {
			results[j] = Exam{Subject: subject, Score: random.next(101)}
		}

		students[i] = Student{
			Name:   "Ученик " + strconv.Itoa(i+1),
			Age:    16 + random.next(4),
			School: 1 + random.next(100),
			Exams:  results,
		}
	}

	return students
}

func countSchools(students []Student) map[int]int {
	counts := make(map[int]int)

	for _, student := range students {
		if _, exists := counts[student.School]; !exists {
			counts[student.School] = 0
		}

		for _, exam := range student.Exams {
			if exam.Score == 100 {
				counts[student.School]++
				break
			}
		}
	}

	return counts
}

func topSchools(counts map[int]int) []SchoolResult {
	result := make([]SchoolResult, 0, len(counts))
	for school, count := range counts {
		result = append(result, SchoolResult{School: school, Count: count})
	}

	sort.Slice(result, func(i, j int) bool {
		if result[i].Count == result[j].Count {
			return result[i].School < result[j].School
		}
		return result[i].Count > result[j].Count
	})

	return result[:min(3, len(result))]
}

func findSchoolsParallel(students []Student, workers int) []SchoolResult {
	parts := make([]map[int]int, workers)
	var group sync.WaitGroup
	start := 0

	for i := 0; i < workers; i++ {
		end := start + len(students)/workers
		if i < len(students)%workers {
			end++
		}

		group.Add(1)
		go func(index int, part []Student) {
			defer group.Done()
			parts[index] = countSchools(part)
		}(i, students[start:end])
		start = end
	}

	group.Wait()
	counts := make(map[int]int)
	for _, part := range parts {
		for school, count := range part {
			counts[school] += count
		}
	}

	return topSchools(counts)
}

func processStudents(students []Student, workers int) error {
	start := time.Now()
	sequential := topSchools(countSchools(students))
	sequentialTime := time.Since(start)

	start = time.Now()
	parallel := findSchoolsParallel(students, workers)
	parallelTime := time.Since(start)

	if !slices.Equal(sequential, parallel) {
		return fmt.Errorf("результаты последовательной и параллельной обработки различаются")
	}

	fmt.Println("=== ТОП-3 ШКОЛ ПО РЕЗУЛЬТАТАМ ЕГЭ ===")
	fmt.Printf("Школьников: %d, горутин обработки: %d\n", len(students), workers)
	fmt.Printf("Последовательно: %.3f мс\n", float64(sequentialTime.Nanoseconds())/1e6)
	fmt.Printf("Параллельно: %.3f мс\n", float64(parallelTime.Nanoseconds())/1e6)
	for i, school := range parallel {
		fmt.Printf("%d. Школа №%d — %d стобалльников\n", i+1, school.School, school.Count)
	}

	if len(parallel) == 0 {
		fmt.Println("Нет данных о школах.")
	}

	fmt.Println("Результаты совпадают.")
	return nil
}

func checkEgeSize(size, workers int) error {
	if size < 0 || size > 1_000_000 || workers < 1 || workers > 256 {
		return fmt.Errorf("размер массива должен быть от 0 до 1000000, число горутин — от 1 до 256")
	}

	return nil
}

func EgeFile(path string, size, workers int) error {
	if err := checkEgeSize(size, workers); err != nil {
		return err
	}

	students, err := readStudents(path, size)
	if err != nil {
		return err
	}

	return processStudents(students, workers)
}

func EgeGenerate(size, workers int, seed int64) error {
	if err := checkEgeSize(size, workers); err != nil {
		return err
	}

	return processStudents(generateStudents(size, seed), workers)
}
