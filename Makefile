CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -O2

all: exam_system

exam_system: main.cpp exam_utils.h
	$(CXX) $(CXXFLAGS) -o $@ main.cpp

tests/unit_tests: tests/unit_tests.cpp exam_utils.h
	$(CXX) $(CXXFLAGS) -o $@ tests/unit_tests.cpp

unit: tests/unit_tests
	./tests/unit_tests

test: unit exam_system
	./tests/smoke_test.sh

# Runs the app in the current folder (data files are created here).
run: exam_system
	./exam_system

# Copies the sample data into demo-data/ and starts the app there, so trying
# it out doesn't touch your real data files.
demo: exam_system
	mkdir -p demo-data
	cp -n examples/questions.txt examples/exams.txt demo-data/ 2>/dev/null || true
	cd demo-data && ../exam_system

clean:
	rm -f exam_system exam_system.exe tests/unit_tests tests/unit_tests.exe *.tmp

help:
	@echo "make / make all  - build ./exam_system"
	@echo "make unit        - run the helper unit tests"
	@echo "make test        - unit tests, then the end-to-end smoke test"
	@echo "make run         - build and start the app in this folder"
	@echo "make demo        - start the app in demo-data/ with the sample questions"
	@echo "make clean       - remove build outputs and temp files"
	@echo "make help        - show this list"

.PHONY: all unit test run demo clean help
