#include "common.h"
#include "z1_race.h"
#include "z2_v22_ege.h"
#include "z3_v2_philosophers.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace std;

void printHelp() {
    cout << "=== ДОСТУПНЫЕ КОМАНДЫ (LAB 4) ===\n"
         << "RACE <threads> <rounds> <seed>\n"
         << "RACE_TIME <threads> <rounds> <repeats> <seed> [csv]\n"
         << "EGE_FILE <csv> <size> <threads>\n"
         << "EGE_GENERATE <size> <threads> <seed>\n"
         << "PHILOSOPHERS <count> <rounds>\n"
         << "HELP\nEXIT\n";
}

bool dispatch(const string& line) {
    istringstream input(line);
    string cmd;
    if (!(input >> cmd) || cmd.front() == '#') return true;

    transform(cmd.begin(), cmd.end(), cmd.begin(), [](unsigned char c) { return toupper(c); });

    if (cmd == "EXIT") return false;
    if (cmd == "HELP") {
        printHelp();
        return true;
    }

    string tail;
    getline(input, tail);
    if (cmd == "EGE_FILE") {
        string args = trim(tail);
        auto split = args.find_last_of(" \t\r\n");
        if (split == string::npos) throw invalid_argument("EGE_FILE <csv> <size> <threads>");
        int workers = readInt<int>(args.substr(split + 1), "Число потоков");

        args = trim(args.substr(0, split));
        split = args.find_last_of(" \t\r\n");
        if (split == string::npos) throw invalid_argument("EGE_FILE <csv> <size> <threads>");
        int size = readInt<int>(args.substr(split + 1), "Размер массива");

        egeFile(trim(args.substr(0, split)), size, workers);
        return true;
    }

    istringstream arguments(tail);
    vector<string> args;
    for (string arg; arguments >> arg;) args.push_back(arg);

    if (cmd == "RACE" && args.size() == 3) {
        printRace(readInt<int>(args[0], "Число потоков"), readInt<int>(args[1], "Число раундов"),
                  readInt<int64_t>(args[2], "Seed"));
    } else if (cmd == "RACE_TIME" && (args.size() == 4 || args.size() == 5)) {
        measureRace(readInt<int>(args[0], "Число потоков"), readInt<int>(args[1], "Число раундов"),
                    readInt<int>(args[2], "Число повторов"), readInt<int64_t>(args[3], "Seed"),
                    args.size() == 5 ? args[4] : "");
    } else if (cmd == "EGE_GENERATE" && args.size() == 3) {
        egeGenerate(readInt<int>(args[0], "Размер массива"), readInt<int>(args[1], "Число потоков"),
                    readInt<int64_t>(args[2], "Seed"));
    } else if (cmd == "PHILOSOPHERS" && args.size() == 2) {
        runPhilosophers(readInt<int>(args[0], "Число философов"), readInt<int>(args[1], "Число раундов"));
    } else {
        throw invalid_argument("Неизвестная команда или неверное число аргументов: " + cmd + ". См. HELP");
    }

    return true;
}

int main(int argc, char** argv) {
    try {
        if (argc == 3 && strcmp(argv[1], "--query") == 0) {
            dispatch(argv[2]);
            return 0;
        }

        if (argc == 3 && strcmp(argv[1], "--file") == 0) {
            ifstream file(argv[2]);
            if (!file) throw runtime_error("Не удалось открыть файл команд");

            int number = 0;
            for (string line; getline(file, line);) {
                ++number;
                try {
                    if (!dispatch(line)) return 0;
                } catch (const exception& error) {
                    throw runtime_error(string(argv[2]) + ", строка " + to_string(number) + ": " + error.what());
                }
            }

            if (file.bad()) throw runtime_error("Ошибка чтения файла команд");
            return 0;
        }

        if (argc == 2 && strcmp(argv[1], "--help") == 0) {
            printHelp();
            return 0;
        }
        if (argc != 1) throw invalid_argument("Используй --query, --file или --help");

        printHelp();
        for (string line; getline(cin, line);) {
            try {
                if (!dispatch(line)) break;
            } catch (const exception& error) {
                cerr << "Ошибка: " << error.what() << '\n';
            }
        }
    } catch (const exception& error) {
        cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
