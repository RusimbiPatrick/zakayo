CXX      ?= c++
CXXFLAGS ?= -O2 -Wall -Wextra -Wpedantic
CPPFLAGS ?= -Iinclude
LDFLAGS  ?=
LDLIBS   ?=
THREAD_FLAGS ?= -pthread

# Keep the language standard and dependency generation even when the caller
# supplies CXXFLAGS or CPPFLAGS on the command line.
override CXXFLAGS += -std=c++20 $(THREAD_FLAGS)
override CPPFLAGS += -MMD -MP
override LDFLAGS += $(THREAD_FLAGS)

BUILD_DIR := build
TARGET    := $(BUILD_DIR)/zakayo
SOURCE_DIRS := core database diagnostics output parser query storage

SOURCES := src/main.cpp $(foreach dir,$(SOURCE_DIRS),$(wildcard src/$(dir)/*.cpp))
OBJECTS := $(patsubst src/%.cpp,$(BUILD_DIR)/obj/%.o,$(SOURCES))
DEPENDS := $(OBJECTS:.o=.d)

.PHONY: all run test clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD_DIR)/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET) $(FILE)

test: $(TARGET)
	sh tests/run_tests.sh ./$(TARGET)

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPENDS)
