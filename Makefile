CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -pthread

BIN := lfg_sim

.PHONY: all clean

all: $(BIN)

$(BIN): main.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

clean:
	rm -f $(BIN) $(BIN).exe
