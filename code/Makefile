CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 -Iinclude -Isrc
# 本机 MSYS2 的 SQLite 安装位置；其他环境可在命令行覆盖：
#   make SQLITE_CFLAGS=... SQLITE_LIBS=...
SQLITE_CFLAGS ?= -ID:/projects/msys2/mingw64/include
SQLITE_LIBS ?= -LD:/projects/msys2/mingw64/lib -lsqlite3

APP := ledger_app.exe
TEST := ledger_tests.exe

APP_SRCS := $(wildcard src/*.cpp)
CORE_SRCS := $(filter-out src/main.cpp,$(APP_SRCS))
APP_OBJS := $(APP_SRCS:.cpp=.o)
CORE_OBJS := $(CORE_SRCS:.cpp=.o)

.PHONY: all test run clean

all: $(APP)

$(APP): $(APP_OBJS)
	$(CXX) $(CXXFLAGS) $(APP_OBJS) -o $@ $(SQLITE_LIBS)

$(TEST): $(CORE_OBJS) tests/test_main.o
	$(CXX) $(CXXFLAGS) $(CORE_OBJS) tests/test_main.o -o $@ $(SQLITE_LIBS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) $(SQLITE_CFLAGS) -c $< -o $@

tests/%.o: tests/%.cpp
	$(CXX) $(CXXFLAGS) $(SQLITE_CFLAGS) -Iinclude -Isrc -c $< -o $@

test: $(TEST)
	./$(TEST)

run: $(APP)
	./$(APP)

clean:
	rm -f src/*.o tests/*.o $(APP) $(TEST)
