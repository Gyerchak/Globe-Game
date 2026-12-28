CXX ?= g++
PKGS := sdl3 freetype2 libpng
CPPFLAGS += -Isrc $(shell pkg-config --cflags $(PKGS))
CXXFLAGS := -std=c++23 -Wall -Wextra -Wpedantic -Wshadow -O3 -flto=auto -DNDEBUG $(EXTRA_FLAGS)
LDLIBS := $(shell pkg-config --libs $(PKGS)) -pthread
SOURCES := $(wildcard src/*.cpp src/render/*.cpp) src/game/game.cpp
OBJECTS := $(patsubst src/%.cpp,.obj/%.o,$(SOURCES))
SHADERS := $(patsubst src/shaders/%,.shaders/%.spv,$(wildcard src/shaders/*.vert src/shaders/*.frag))
export TMPDIR := $(CURDIR)/.obj
.PHONY: all test validate
all: Globe
Globe: $(OBJECTS) $(SHADERS) | .data/earth.map
	$(CXX) $(CXXFLAGS) $(OBJECTS) $(LDLIBS) -o $@
.data/earth.map: assets/earth/atlas.png assets/earth/land.txt .obj/build-map
	@mkdir -p $(@D)
	.obj/build-map
.obj/build-map: import/cache.cpp src/render/geography.hpp src/map.hpp src/game/game.hpp src/game/game.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) -std=c++23 -O3 -Wall -Wextra -Wpedantic import/cache.cpp src/game/game.cpp $(LDLIBS) -o $@
.obj/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
.shaders/%.spv: src/shaders/%
	@mkdir -p $(@D) .obj
	glslc --target-env=vulkan1.0 -O $< -o $@
validate: $(SHADERS)
	@for s in $^; do spirv-val --target-env vulkan1.0 $$s || exit 1; done
.obj/sim-tests: src/game/game.cpp src/game/tests.cpp src/game/game.hpp
	@mkdir -p .obj
	$(CXX) $(CPPFLAGS) -std=c++23 -O2 -Wall -Wextra src/game/game.cpp src/game/tests.cpp -o $@
.obj/map-tests: tests/map.cpp src/map.hpp
	@mkdir -p .obj
	$(CXX) $(CPPFLAGS) -std=c++23 -O2 -Wall -Wextra tests/map.cpp -o $@
test: validate .obj/sim-tests .obj/map-tests
	.obj/map-tests
	.obj/sim-tests .obj
-include $(OBJECTS:.o=.d)
