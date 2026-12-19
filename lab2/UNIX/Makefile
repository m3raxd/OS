CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -pedantic
LDLIBS ?= -pthread
WORKERS = add subtract divide multiply sqrt_worker

.PHONY: all clean
all: lab2 $(WORKERS)

lab2: main.cpp solver.cpp solver.hpp ipc.hpp
	$(CXX) $(CXXFLAGS) main.cpp solver.cpp -o $@ $(LDLIBS)

$(WORKERS): %: %.cpp worker_runtime.hpp ipc.hpp solver.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDLIBS)

clean:
	rm -f lab2 $(WORKERS)
