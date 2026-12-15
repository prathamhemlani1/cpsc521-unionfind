# Build every src/<name>.cpp into bin/<name>.
#   make             build everything
#   make bin/seq_cc  build one program
#   make clean       delete bin/
# If third_party/parlaylib exists, also builds bin/par_cc_parlay
# (par_cc on ParlayLib's work-stealing scheduler instead of OpenMP).
CXX      = g++
CXXFLAGS = -O3 -march=native -std=c++17 -fopenmp -Wall -Wextra

SRCS    = $(wildcard src/*.cpp)
BINS    = $(patsubst src/%.cpp,bin/%,$(SRCS))
HEADERS = $(wildcard src/*.hpp)

PARLAY_INC = third_party/parlaylib/include
ifneq ($(wildcard $(PARLAY_INC)/parlay/parallel.h),)
BINS += bin/par_cc_parlay
endif

all: $(BINS)

bin/%: src/%.cpp $(HEADERS) | bin
	$(CXX) $(CXXFLAGS) $< -o $@

bin/par_cc_parlay: src/par_cc.cpp $(HEADERS) | bin
	$(CXX) $(CXXFLAGS) -DUSE_PARLAY -I$(PARLAY_INC) -pthread $< -o $@

bin:
	mkdir -p bin

clean:
	rm -rf bin

.PHONY: all clean
