# ==============================================================================
# Airline Reservation System - Linux build (GNU Make + g++, C++17)
#
#   make                 build the application            -> bin/AirlineReservationSystem
#   make tests           build every test suite            -> bin/tests/<dir>/test_<Name>
#   make test            build + run all tiers             (scripts/run_tests.sh --tier all)
#   make test-l0|l1|l2   build + run one tier              (Catch2 tags [L0] / [L1] / [L2])
#   make test-xml        all tiers with JUnit XML          -> reports/junit_all_<suite>.xml
#   make list-suites     print suite, source and tiers
#   make SANITIZE=1 ...  build with AddressSanitizer + UndefinedBehaviorSanitizer
#
# Test suites are discovered automatically: any tests/unit/**/test_*.cpp is a suite, so a new test file is
# built and run by CI without editing this file or the Jenkinsfile. Object files carry -MMD dependency
# tracking, so editing a header or a source file always rebuilds every binary that uses it.
# ==============================================================================

CXX      ?= g++
CXXSTD   := -std=c++17
WARNINGS := -Wall -Wextra
OPTFLAGS ?= -O0 -g
INC_FLAGS := -Iinclude -Iinclude/core -Iinclude/crew -Iinclude/payment -Iinclude/reports \
             -Iinclude/repositories -Iinclude/roles -Iinclude/system -Iinclude/utils -Ithird_party

ifeq ($(SANITIZE),1)
  SAN_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
endif

CPPFLAGS += $(INC_FLAGS) -MMD -MP
CXXFLAGS += $(CXXSTD) $(WARNINGS) $(OPTFLAGS) $(SAN_FLAGS)
LDFLAGS  += $(SAN_FLAGS)

BUILD_DIR := build
OBJ_DIR   := $(BUILD_DIR)/obj
BIN_DIR   := bin
TARGET    := $(BIN_DIR)/AirlineReservationSystem
LIB       := $(BUILD_DIR)/libars.a

# Application sources. main.cpp and the interactive Menu are the UI layer; everything else is the testable
# core library that every test suite links against.
APP_SRCS  := $(sort $(shell find src -name '*.cpp'))
UI_SRCS   := src/main.cpp src/system/Menu.cpp
LIB_SRCS  := $(filter-out $(UI_SRCS),$(APP_SRCS))
LIB_OBJS  := $(LIB_SRCS:%.cpp=$(OBJ_DIR)/%.o)
UI_OBJS   := $(UI_SRCS:%.cpp=$(OBJ_DIR)/%.o)

TEST_SRCS := $(sort $(shell find tests/unit -name 'test_*.cpp'))
TEST_OBJS := $(TEST_SRCS:%.cpp=$(OBJ_DIR)/%.o)
TEST_BINS := $(patsubst tests/unit/%.cpp,$(BIN_DIR)/tests/%,$(TEST_SRCS))

DEPS := $(LIB_OBJS:.o=.d) $(UI_OBJS:.o=.d) $(TEST_OBJS:.o=.d)

.DEFAULT_GOAL := all

# ------------------------------------------------------------------------------ build
all: $(TARGET)

$(TARGET): $(UI_OBJS) $(LIB)
	@mkdir -p $(@D)
	$(CXX) $(LDFLAGS) $^ -o $@
	@echo "Build complete: $@"

$(LIB): $(LIB_OBJS)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

tests: $(TEST_BINS)

$(BIN_DIR)/tests/%: $(OBJ_DIR)/tests/unit/%.o $(LIB)
	@mkdir -p $(@D)
	$(CXX) $(LDFLAGS) $^ -o $@

# ------------------------------------------------------------------------------ run
run: $(TARGET)
	./$(TARGET)

test:
	./scripts/run_tests.sh --tier all

test-l0:
	./scripts/run_tests.sh --tier l0

test-l1:
	./scripts/run_tests.sh --tier l1

test-l2:
	./scripts/run_tests.sh --tier l2

test-all: test

test-xml:
	./scripts/run_tests.sh --tier all --xml

list-suites:
	@./scripts/run_tests.sh --list

# ------------------------------------------------------------------------------ housekeeping
clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

rebuild: clean
	$(MAKE) all

.PHONY: all tests run test test-l0 test-l1 test-l2 test-all test-xml list-suites clean rebuild
# Keep object files when a link fails, so the next run only redoes the link.
.SECONDARY: $(LIB_OBJS) $(UI_OBJS) $(TEST_OBJS)

-include $(DEPS)
