CXX ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 \
	-finput-charset=UTF-8 -fexec-charset=UTF-8 -MMD -MP -Iinclude

# 本机 MSYS2 SQLite；其他环境可覆盖：
#   make SQLITE_CFLAGS=... SQLITE_LIBS=...
SQLITE_CFLAGS ?= -ID:/projects/msys2/mingw64/include
SQLITE_LIBS ?= -LD:/projects/msys2/mingw64/lib -lsqlite3

APP := ledger_v2.exe
TEST := ledger_v2_tests.exe
UNIT_TEST := ledger_v2_unit_tests.exe

APP_SRCS := $(wildcard src/*.cpp src/core/*.cpp src/domain/*.cpp \
	src/application/*.cpp src/infrastructure/*.cpp src/presentation/*.cpp)
CORE_SRCS := $(filter-out src/main.cpp,$(APP_SRCS))
APP_OBJS := $(APP_SRCS:.cpp=.o)
CORE_OBJS := $(CORE_SRCS:.cpp=.o)
DEPS := $(APP_OBJS:.o=.d) tests/framework_tests.d tests/unit_tests.d

.PHONY: all test unit_test run clean

all: $(APP)

$(APP): $(APP_OBJS)
	$(CXX) $(CXXFLAGS) $(APP_OBJS) -o $@ $(SQLITE_LIBS)

$(TEST): $(CORE_OBJS) tests/framework_tests.o
	$(CXX) $(CXXFLAGS) $(CORE_OBJS) tests/framework_tests.o -o $@ $(SQLITE_LIBS)

$(UNIT_TEST): $(CORE_OBJS) tests/unit_tests.o
	$(CXX) $(CXXFLAGS) $(CORE_OBJS) tests/unit_tests.o -o $@ $(SQLITE_LIBS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) $(SQLITE_CFLAGS) -c $< -o $@

tests/%.o: tests/%.cpp
	$(CXX) $(CXXFLAGS) $(SQLITE_CFLAGS) -Iinclude -c $< -o $@

unit_test: $(UNIT_TEST)
	./$(UNIT_TEST)

test: $(TEST) $(UNIT_TEST)
	./$(TEST)
	./$(UNIT_TEST)

run: $(APP)
	./$(APP)

clean:
	rm -f $(APP_OBJS) $(DEPS) tests/*.o $(APP) $(TEST) $(UNIT_TEST)

-include $(DEPS)
