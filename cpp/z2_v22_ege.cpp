#include "z2_v22_ege.h"
#include "common.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <unordered_map>

using namespace std;

struct Exam {
    string subject;
    int score;
};

struct Student {
    string name;
    int age;
    int school;
    vector<Exam> exams;
};

struct SchoolResult {
    int school;
    int count;
    bool operator==(const SchoolResult& other) const {
        return school == other.school && count == other.count;
    }
};

using SchoolCounts = unordered_map<int, int>;

static bool readCsvRow(istream& file, vector<string>& row, int& line, int& startLine) {
    row.clear();
    string text;
    string field;
    bool quoted = false;
    bool closed = false;

    while (getline(file, text)) {
        ++line;
        if (!text.empty() && text.back() == '\r') text.pop_back();

        if (!quoted) {
            if (text.empty()) continue;
            startLine = line;
        }

        for (size_t i = 0; i < text.size(); ++i) {
            char c = text[i];
            if (quoted) {
                if (c != '"') {
                    field += c;
                } else if (i + 1 < text.size() && text[i + 1] == '"') {
                    field += '"';
                    ++i;
                } else {
                    quoted = false;
                    closed = true;
                }
                continue;
            }

            if (c == ';') {
                row.push_back(move(field));
                field.clear();
                closed = false;
            } else if (closed) {
                throw invalid_argument("Лишние данные после закрывающей кавычки");
            } else if (c == '"' && trim(field).empty()) {
                field.clear();
                quoted = true;
            } else if (c == '"') {
                throw invalid_argument("Кавычка внутри незаключённого в кавычки поля");
            } else {
                field += c;
            }
        }

        if (!quoted) {
            row.push_back(move(field));
            return true;
        }

        field += '\n';
    }

    if (quoted) throw invalid_argument("Незакрытая кавычка в CSV");
    if (file.bad()) throw runtime_error("Ошибка чтения CSV");
    return false;
}

static vector<Student> readStudents(const string& path, int size) {
    ifstream file(path);
    if (!file) throw runtime_error("Не удалось открыть файл " + path);

    vector<Student> students;
    students.reserve(size);
    vector<string> row;
    int line = 0;
    int startLine = 0;

    try {
        while (readCsvRow(file, row, line, startLine)) {
            if (students.size() == static_cast<size_t>(size)) {
                throw invalid_argument("Ожидалось " + to_string(size) + " записей, найдена лишняя запись");
            }
            if (row.size() < 3) throw invalid_argument("Ожидаются ФИО, возраст и номер школы");

            Student student{
                trim(row[0]), readInt<int>(row[1], "Возраст"), readInt<int>(row[2], "Номер школы"), {}
            };
            if (student.name.empty() || student.age < 1 || student.school < 1) {
                throw invalid_argument("Неверные данные школьника");
            }

            for (size_t i = 3; i < row.size(); ++i) {
                auto separator = row[i].find('=');
                if (separator == string::npos) throw invalid_argument("Ожидается результат предмет=балл");

                const string& result = row[i];
                string subject = trim(result.substr(0, separator));
                int score = readInt<int>(result.substr(separator + 1), "Балл ЕГЭ");
                if (subject.empty() || score < 0 || score > 100) {
                    throw invalid_argument("Неверный результат ЕГЭ");
                }

                student.exams.push_back({move(subject), score});
            }

            students.push_back(move(student));
        }
    } catch (const invalid_argument& error) {
        throw invalid_argument("CSV, строка " + to_string(startLine) + ": " + error.what());
    }

    if (students.size() != static_cast<size_t>(size)) {
        throw invalid_argument("Ожидалось " + to_string(size) + " записей, прочитано " +
                               to_string(students.size()));
    }

    return students;
}

static vector<Student> generateStudents(int size, int64_t seed) {
    Random random(seed);
    vector<Student> students;
    students.reserve(size);

    for (int i = 0; i < size; ++i) {
        Student student{"Ученик " + to_string(i + 1), 0, 0, {
            {"Математика", random.next(101)},
            {"Русский язык", random.next(101)},
            {"Информатика", random.next(101)}
        }};
        student.age = 16 + random.next(4);
        student.school = 1 + random.next(100);
        students.push_back(move(student));
    }

    return students;
}

static SchoolCounts countSchools(vector<Student>::const_iterator first, vector<Student>::const_iterator last) {
    SchoolCounts counts;

    for (; first != last; ++first) {
        const auto& student = *first;
        int& count = counts[student.school];
        for (const auto& exam : student.exams) {
            if (exam.score == 100) {
                ++count;
                break;
            }
        }
    }

    return counts;
}

static vector<SchoolResult> topSchools(const SchoolCounts& counts) {
    vector<SchoolResult> result;
    result.reserve(counts.size());

    for (const auto& entry : counts) result.push_back({entry.first, entry.second});

    sort(result.begin(), result.end(), [](const SchoolResult& left, const SchoolResult& right) {
        if (left.count != right.count) return left.count > right.count;
        return left.school < right.school;
    });

    if (result.size() > 3) result.resize(3);
    return result;
}

static vector<SchoolResult> findSchoolsParallel(const vector<Student>& students, int workers) {
    vector<SchoolCounts> parts(workers);
    size_t base = students.size() / workers;
    size_t extra = students.size() % workers;

    runThreads(workers, [&](int worker) {
        size_t index = worker;
        size_t start = index * base + min(index, extra);
        size_t length = base + (index < extra);
        parts[worker] = countSchools(students.begin() + start, students.begin() + start + length);
    });

    SchoolCounts total;
    for (const auto& part : parts) {
        for (const auto& entry : part) total[entry.first] += entry.second;
    }

    return topSchools(total);
}

static void processStudents(const vector<Student>& students, int workers) {
    auto start = chrono::steady_clock::now();
    auto sequential = topSchools(countSchools(students.begin(), students.end()));
    auto sequentialTime = chrono::steady_clock::now() - start;

    start = chrono::steady_clock::now();
    auto parallel = findSchoolsParallel(students, workers);
    auto parallelTime = chrono::steady_clock::now() - start;

    if (sequential != parallel) throw logic_error("Результаты двух способов обработки различаются");

    cout << "=== ТОП-3 ШКОЛ ПО РЕЗУЛЬТАТАМ ЕГЭ ===\n";
    cout << "Школьников: " << students.size() << ", потоков обработки: " << workers << '\n';
    cout << fixed << setprecision(3)
         << "Последовательно: " << chrono::duration<double, milli>(sequentialTime).count() << " мс\n"
         << "Параллельно: " << chrono::duration<double, milli>(parallelTime).count() << " мс\n";

    for (size_t i = 0; i < parallel.size(); ++i) {
        cout << i + 1 << ". Школа №" << parallel[i].school << " — " << parallel[i].count << " стобалльников\n";
    }

    if (parallel.empty()) cout << "Нет данных о школах.\n";
    cout << "Результаты совпадают.\n";
}

static void checkSize(int size, int workers) {
    if (size < 0 || size > 1000000 || workers < 1 || workers > 256) {
        throw invalid_argument("Размер массива от 0 до 1000000, число потоков от 1 до 256");
    }
}

void egeFile(const string& path, int size, int workers) {
    checkSize(size, workers);
    processStudents(readStudents(path, size), workers);
}

void egeGenerate(int size, int workers, int64_t seed) {
    checkSize(size, workers);
    processStudents(generateStudents(size, seed), workers);
}
