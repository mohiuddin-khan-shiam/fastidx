CXX ?= g++
CXXFLAGS ?= -std=c++20 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -O2
CPPFLAGS ?= -Iinclude

SRCS := src/tokenizer.cpp src/query.cpp src/index.cpp src/bench.cpp
BIN := fastidx
TEST_BIN := test_fastidx

.PHONY: all test clean

all: $(BIN)

$(BIN): src/main.cpp $(SRCS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) src/main.cpp $(SRCS) -o $(BIN)

$(TEST_BIN): tests/test_fastidx.cpp $(SRCS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/test_fastidx.cpp $(SRCS) -o $(TEST_BIN)

test: $(BIN) $(TEST_BIN)
	./$(TEST_BIN)
	./$(BIN) index examples/docs -o smoke.idx
	./$(BIN) search smoke.idx "\"inverted index\"" --no-color
	./$(BIN) --bench --docs 100 --iterations 50
	rm -f smoke.idx

clean:
	rm -f $(BIN) $(BIN).exe $(TEST_BIN) $(TEST_BIN).exe *.idx *.o
