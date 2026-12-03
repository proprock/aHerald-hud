# Host tests of the pure firmware core: run with `make -C test/host test`. Needs a C++17 compiler
# and IDF_PATH (for cJSON, the JSON parser the firmware uses through ESP-IDF's json component).
IDF_PATH ?= $(HOME)/esp/esp-idf
CJSON := $(IDF_PATH)/components/json/cJSON
ROOT := ../..
BUILD := build
CXXFLAGS := -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
	-I$(ROOT)/main/core -I$(ROOT)/main/seeed -I$(CJSON) -I$(BUILD)
CFLAGS := -O1 -g -fsanitize=address,undefined -I$(CJSON)
SOURCES := $(wildcard $(ROOT)/main/core/*.cpp) $(ROOT)/main/seeed/canvas.cpp \
	$(ROOT)/main/seeed/font.cpp test_main.cpp

.PHONY: test clean
test: $(BUILD)/host_tests
	./$(BUILD)/host_tests $(ROOT)/test/fixtures $(BUILD)

$(BUILD)/cJSON.o: $(CJSON)/cJSON.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

# The mascot images, made by the firmware build's script from test frames of known shape
# (test/fixtures/mascots), so the tests do not depend on the art in assets/mascots.
$(BUILD)/mascots_data.h: $(ROOT)/scripts/mascots.py $(wildcard $(ROOT)/test/fixtures/mascots/*.pgm) | $(BUILD)
	python3 $(ROOT)/scripts/mascots.py $(ROOT)/test/fixtures/mascots $@

$(BUILD)/host_tests: $(SOURCES) $(wildcard $(ROOT)/main/core/*.h) $(BUILD)/cJSON.o $(BUILD)/mascots_data.h | $(BUILD)
	$(CXX) $(CXXFLAGS) $(SOURCES) $(BUILD)/cJSON.o -o $@

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)
