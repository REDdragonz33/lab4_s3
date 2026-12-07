CXX ?= g++
CXXFLAGS ?= -Wall -Wextra -Wpedantic -O2
GO ?= go

CPP_TASKS = cpp/z1_race.cpp cpp/z2_v22_ege.cpp cpp/z3_v2_philosophers.cpp
CPP_HEADERS = $(wildcard cpp/*.h)

.PHONY: all go bench check clean

all: lab4_app

lab4_app: cpp/main.cpp $(CPP_TASKS) $(CPP_HEADERS) Makefile
	$(CXX) $(CXXFLAGS) -std=c++11 -pthread cpp/main.cpp $(CPP_TASKS) -o $@

go:
	cd go && $(GO) build -o ../lab4_go .

bench: lab4_bench

lab4_bench: cpp/race_bench.cpp cpp/z1_race.cpp $(CPP_HEADERS) Makefile
	@pkg-config --exists benchmark || { \
		echo 'Для make bench установи libbenchmark-dev и pkg-config.' >&2; exit 1; \
	}
	$(CXX) $(CXXFLAGS) -std=c++11 -pthread $$(pkg-config --cflags benchmark) cpp/race_bench.cpp cpp/z1_race.cpp -o $@ $$(pkg-config --libs benchmark)

check: lab4_app
	./lab4_app --file tests.txt

clean:
	rm -f lab4_app lab4_bench lab4_go
