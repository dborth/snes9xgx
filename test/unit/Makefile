CXX ?= g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover

run: gamedb_test
	./gamedb_test

gamedb_test: gamedb_test.cpp ../../source/gamedb.cpp ../../source/gamedb.h ../../source/gamedb_data.h
	$(CXX) $(CXXFLAGS) -o $@ gamedb_test.cpp

clean:
	rm -f gamedb_test

.PHONY: run clean
