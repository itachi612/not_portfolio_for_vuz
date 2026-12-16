CXX ?= c++
CC ?= cc
CXXFLAGS ?= -O2 -Wall -Wextra
CPPFLAGS += -Ivendor $(shell pkg-config --cflags libsodium)
LIBS = $(shell pkg-config --libs libsodium)
SDL = $(shell pkg-config --cflags --libs sdl2)
SYS = -pthread
ifeq ($(shell uname -s),Linux)
SYS += -ldl
endif
ifeq ($(OS),Windows_NT)
SYS = -lws2_32 -ladvapi32
EXT = .exe
endif
H = $(wildcard src/*.hpp)
.PHONY: all tests test clean
all: build/server$(EXT) build/client$(EXT)
tests: build/rules$(EXT) build/check$(EXT) build/transport$(EXT)
test: all tests
	bash tests/run.sh
build:
	mkdir -p build
build/sqlite3.o: vendor/sqlite3.c vendor/sqlite3.h | build
	$(CC) -O1 -DSQLITE_OMIT_LOAD_EXTENSION -c $< -o $@
build/server$(EXT): src/server.cpp $(H) build/sqlite3.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $< build/sqlite3.o $(LIBS) $(SYS) -o $@
build/client$(EXT): src/client.cpp $(H) vendor/stb_truetype.h | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $< $(SDL) $(LIBS) $(SYS) -o $@
	mkdir -p build/assets
	cp assets/* build/assets/
build/rules$(EXT): tests/rules.cpp $(H) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $< $(LIBS) $(SYS) -o $@
build/check$(EXT): tests/integration.cpp $(H) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $< $(LIBS) $(SYS) -o $@
build/transport$(EXT): tests/transport.cpp $(H) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 $< $(LIBS) $(SYS) -o $@
clean:
	rm -f build/sqlite3.o build/server$(EXT) build/client$(EXT) build/rules$(EXT) build/check$(EXT) build/transport$(EXT)

