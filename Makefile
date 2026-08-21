CXX      ?= g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Iinclude

SRC      := src/order_book.cpp

.PHONY: all test bench demo clean

all: test

# Tests build with -O0 -g so debugger line numbers are accurate.
test: $(SRC) tests/test_order_book.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -O0 -g $(SRC) tests/test_order_book.cpp -o build/tests
	@echo ""
	@./build/tests

# Benchmarks build with -O2. Never quote numbers from an -O0 build.
bench: $(SRC) bench/bench_order_book.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -O2 -DNDEBUG $(SRC) bench/bench_order_book.cpp -o build/bench
	@./build/bench

clean:
	rm -rf build

# Terminal depth-of-book visualizer.
demo: $(SRC) bench/depth_demo.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -O2 $(SRC) bench/depth_demo.cpp -o build/demo
	@./build/demo
