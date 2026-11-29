# Light Kick TV for PS5
#
# The PS5 title itself is built by ./build.sh (the ps5-native-app-boilerplate
# kit does the linking, the runtime and the packaging). This Makefile builds
# the PC preview: the same drawing code, compiled for the computer, writing the
# screens as pictures. No console and no controller needed.
#
#   make preview        build it
#   tools/preview.sh    build it and write build/preview/*.png
#   make clean

CXX ?= g++
CC ?= gcc

BUILD := build
OBJ := $(BUILD)/obj
OUT := $(BUILD)/preview/preview

# main.cpp is the console's entry point; the preview brings its own.
APP_SOURCES := $(filter-out src/main.cpp,$(wildcard src/*.cpp))
OBJECTS := $(patsubst src/%.cpp,$(OBJ)/%.o,$(APP_SOURCES)) $(OBJ)/preview.o $(OBJ)/stb_impl.o

FLAGS := -pthread -DSTARTER_PREVIEW -O2 -Wall -Wextra -std=c++20 -fno-exceptions -fno-rtti -Isrc -MMD -MP

.PHONY: all preview clean

all: preview

preview: $(OUT)

$(OUT): $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJECTS) -pthread -lm -o$@

$(OBJ)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(FLAGS) -c $< -o $@

$(OBJ)/preview.o: preview/preview.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(FLAGS) -Ipreview -c $< -o $@

# stb_image and stb_truetype are C, and huge: -O0 keeps the preview build quick.
$(OBJ)/stb_impl.o: src/stb_impl.c
	@mkdir -p $(dir $@)
	$(CC) -DSTARTER_PREVIEW -O0 -std=c11 -Isrc -c $< -o $@

clean:
	rm -rf $(BUILD)

# Header changes rebuild what includes them.
-include $(OBJECTS:.o=.d)
