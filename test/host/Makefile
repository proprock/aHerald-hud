# Host tests of the pure firmware core: run with `make -C test/host test`. Needs a C++17 compiler
# and IDF_PATH (for cJSON, the JSON parser the firmware uses through ESP-IDF's json component).
IDF_PATH ?= $(HOME)/esp/esp-idf
CJSON := $(IDF_PATH)/components/json/cJSON
ROOT := ../..
BUILD := build
OBJ := $(BUILD)/obj
CXXFLAGS := -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	-I$(ROOT)/main/core -I$(ROOT)/main/seeed -I$(CJSON) -I$(BUILD)
CFLAGS := -O1 -g -fsanitize=address,undefined -I$(CJSON)
# Each source is compiled to its own object, with the headers it includes recorded (-MMD -MP), so
# an edit rebuilds only what depends on it and the objects build in parallel (HUD-067). All
# cores by default; `make -jN` on the command line overrides it.
DEPFLAGS = -MMD -MP
ifeq ($(filter -j%,$(MAKEFLAGS)),)
MAKEFLAGS += -j$(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)
endif

CORE := $(wildcard $(ROOT)/main/core/*.cpp)
OBJECTS := $(patsubst $(ROOT)/main/core/%.cpp,$(OBJ)/core/%.o,$(CORE)) \
	$(OBJ)/seeed/canvas.o $(OBJ)/seeed/font.o $(OBJ)/test_main.o $(OBJ)/cJSON.o

.PHONY: test clean
test: $(BUILD)/host_tests
	./$(BUILD)/host_tests $(ROOT)/test/fixtures $(BUILD)

$(BUILD)/host_tests: $(OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

# The generated header comes first: mascot.cpp includes it, and before the first build no
# dependency file says so yet.
$(OBJ)/core/%.o: $(ROOT)/main/core/%.cpp | $(BUILD)/mascots_data.h $(OBJ)/core
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -c $< -o $@

$(OBJ)/seeed/%.o: $(ROOT)/main/seeed/%.cpp | $(OBJ)/seeed
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -c $< -o $@

# The one large file: variable tracking for the debugger took about half of its 70 s compile.
# ASan's and UBSan's reports name files and lines from the line table, which stays.
$(OBJ)/test_main.o: test_main.cpp | $(BUILD)/mascots_data.h $(OBJ)
	$(CXX) $(CXXFLAGS) -fno-var-tracking $(DEPFLAGS) -c $< -o $@

$(OBJ)/cJSON.o: $(CJSON)/cJSON.c | $(OBJ)
	$(CC) $(CFLAGS) -c $< -o $@

# The mascot images, made by the firmware build's script from test frames of known shape
# (test/fixtures/mascots), so the tests do not depend on the art in assets/mascots.
$(BUILD)/mascots_data.h: $(ROOT)/scripts/mascots.py $(wildcard $(ROOT)/test/fixtures/mascots/*.pgm) | $(BUILD)
	python3 $(ROOT)/scripts/mascots.py $(ROOT)/test/fixtures/mascots $@

$(BUILD) $(OBJ) $(OBJ)/core $(OBJ)/seeed:
	mkdir -p $@

clean:
	rm -rf $(BUILD)

-include $(OBJECTS:.o=.d)
