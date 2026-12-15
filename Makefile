CXX      = g++
CXXFLAGS = -O3 -march=native -std=c++17 -fopenmp -Wall -Wextra

SRCS    = $(wildcard src/*.cpp)
BINS    = $(patsubst src/%.cpp,bin/%,$(SRCS))
HEADERS = $(wildcard src/*.hpp)

all: $(BINS)

bin/%: src/%.cpp $(HEADERS) | bin
	$(CXX) $(CXXFLAGS) $< -o $@

bin:
	mkdir -p bin

clean:
	rm -rf bin

.PHONY: all clean
