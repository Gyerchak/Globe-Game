CXX ?= g++
NET := libzmq libsodium
PKGS := sdl3 freetype2 libpng $(NET)
CPPFLAGS += -Isrc $(shell pkg-config --cflags $(PKGS))
CXXFLAGS := -std=c++23 -Wall -Wextra -Wpedantic -Wshadow -O3 -flto=auto -DNDEBUG $(EXTRA_FLAGS)
LDLIBS = $(shell pkg-config --libs $(PKGS)) -pthread
SOURCES := $(wildcard src/*.cpp src/render/*.cpp src/net/*.cpp) src/game/game.cpp
OBJECTS := $(patsubst src/%.cpp,.obj/%.o,$(SOURCES))
SHADERS := $(patsubst src/shaders/%,.shaders/%.spv,$(wildcard src/shaders/*.vert src/shaders/*.frag))
export TMPDIR := $(CURDIR)/.obj
.PHONY: all test validate test-server
all: Globe GlobeServer
SERVER_OBJS := .obj/server.o .obj/server/game.o .obj/server/match.o .obj/server/online.o
NET_FLAGS = -Isrc $(shell pkg-config --cflags $(NET))
NET_LIBS = $(shell pkg-config --libs $(NET)) -pthread
GlobeServer: $(SERVER_OBJS)
	$(CXX) $(CXXFLAGS) $^ $(NET_LIBS) -o $@
.obj/server.o: server/main.cpp
	@mkdir -p $(@D)
	$(CXX) $(NET_FLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
.obj/server/%.o: src/net/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(NET_FLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
.obj/server/game.o: src/game/game.cpp
	@mkdir -p $(@D)
	$(CXX) $(NET_FLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
Globe: $(OBJECTS) $(SHADERS) | .data/earth.map
	$(CXX) $(CXXFLAGS) $(OBJECTS) $(LDLIBS) -o $@
.data/earth.map: assets/earth/atlas.png assets/earth/gebco.png assets/earth/land.txt .obj/build-map
	@mkdir -p $(@D)
	.obj/build-map
.obj/build-map: import/cache.cpp src/render/geography.hpp src/map.hpp src/game/game.hpp src/game/game.cpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O3 -Wall -Wextra -Wpedantic import/cache.cpp src/game/game.cpp $(shell pkg-config --cflags --libs libpng) -pthread -o $@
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
.obj/online-tests: tests/online.cpp $(filter-out .obj/server.o,$(SERVER_OBJS))
	@mkdir -p $(@D)
	$(CXX) $(NET_FLAGS) $(CXXFLAGS) $^ $(NET_LIBS) -o $@
test-server: GlobeServer .obj/online-tests
	.obj/online-tests .obj
	sh tests/dedicated.sh
WORLD_SOURCES := $(foreach type,planet world_map sandbox strategy society dynasty provinces dispatch academy treasury,src/$(type).cpp src/$(type).hpp) src/render/geography.hpp
.obj/planet-tests: tests/planet.cpp $(WORLD_SOURCES) | .data/earth.map
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/operations-tests: tests/operations.cpp src/strategy.cpp src/strategy.hpp src/planet.hpp src/planet.cpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/treasury-tests: tests/treasury.cpp src/treasury.cpp src/treasury.hpp src/planet.cpp src/planet.hpp src/provinces.cpp src/provinces.hpp src/society.cpp src/society.hpp src/strategy.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/academy-tests: tests/academy.cpp src/planet.cpp src/planet.hpp src/provinces.cpp src/provinces.hpp src/society.cpp src/society.hpp src/academy.cpp src/academy.hpp src/strategy.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/dispatch-tests: tests/dispatch.cpp $(WORLD_SOURCES)
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/realm-tests: tests/realm.cpp $(WORLD_SOURCES) | .data/earth.map
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/dynasty-tests .obj/society-tests .obj/provinces-tests: .obj/%-tests: tests/%.cpp src/%.cpp src/%.hpp src/planet.cpp src/planet.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/editor-tests: tests/editor.cpp src/editor.cpp src/editor.hpp src/planet.cpp src/planet.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/strategy-tests: tests/strategy.cpp src/strategy.cpp src/strategy.hpp src/planet.cpp src/planet.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra $(filter %.cpp,$^) -o $@
test: validate .obj/treasury-tests .obj/operations-tests .obj/academy-tests .obj/dispatch-tests .obj/realm-tests .obj/dynasty-tests .obj/society-tests .obj/provinces-tests .obj/sim-tests .obj/map-tests .obj/planet-tests .obj/editor-tests .obj/strategy-tests test-server
	.obj/treasury-tests
	.obj/operations-tests
	.obj/academy-tests
	.obj/dispatch-tests
	.obj/realm-tests
	.obj/dynasty-tests
	.obj/society-tests
	.obj/provinces-tests
	.obj/editor-tests .obj
	.obj/strategy-tests
	.obj/planet-tests
	.obj/map-tests
	.obj/sim-tests .obj
-include $(OBJECTS:.o=.d) $(SERVER_OBJS:.o=.d)

.PHONY: server-package
server-package: build/globe-server-source.tar.gz
SERVER_FILES := Makefile LICENSE docs/multiplayer.md docs/lobby.png server/main.cpp \
    src/game/game.cpp src/game/game.hpp src/net/match.cpp src/net/match.hpp \
    src/net/online.cpp src/net/online.hpp tests/online.cpp tests/dedicated.sh
build/globe-server-source.tar.gz: $(SERVER_FILES)
	@mkdir -p $(@D)
	tar -czf $@ --transform='s,^,globe-server/,' $(SERVER_FILES)
