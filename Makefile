CXX      = c++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra

sim: main.cpp engine.h
	$(CXX) $(CXXFLAGS) main.cpp -o sim

run: sim
	./sim

clean:
	rm -f sim results.csv

.PHONY: run clean
