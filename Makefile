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
WORLD_MODULES := planet sandbox strategy society provinces dynasty dispatch academy treasury
WORLD_OBJS := $(addprefix .obj/,$(addsuffix .o,$(WORLD_MODULES)))
SERVER_OBJS := $(WORLD_OBJS) .obj/server.o .obj/server/game.o .obj/server/match.o .obj/server/online.o
NET_FLAGS = -Isrc $(shell pkg-config --cflags $(NET))
NET_LIBS = $(shell pkg-config --libs $(NET)) -pthread
$(WORLD_OBJS): .obj/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) -Isrc $(CXXFLAGS) -MMD -MP -c $< -o $@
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
.obj/build-map: import/cache.cpp src/render/geography.hpp src/earth_cache.hpp src/map.hpp src/game/game.hpp src/game/game.cpp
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
.obj/detail-tests: tests/detail.cpp src/detail.cpp src/detail.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O3 -Wall -Wextra $(filter %.cpp,$^) -o $@
.obj/detail-tool: import/detail.cpp src/detail.cpp src/detail.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O3 -Wall -Wextra $(filter %.cpp,$^) -o $@
.PHONY: detail-pack verify-detail
detail-pack: assets/earth/detail.pack
assets/earth/detail.pack: assets/earth/detail.bin | .obj/detail-tool
	@set -e; temp="$@.$$$$.tmp"; .obj/detail-tool build "$<" "$$temp"; \
	    .obj/detail-tool verify "$<" "$$temp"; mv -f "$$temp" "$@"
verify-detail: .obj/detail-tool .obj/detail-tests
	.obj/detail-tool verify assets/earth/detail.bin assets/earth/detail.pack
	.obj/detail-tests assets/earth/detail.bin assets/earth/detail.pack
.obj/tile-tests: tests/tiles.cpp src/strategy.hpp src/world_tiles.cpp src/world_map.cpp src/world_tiles.hpp src/world_map.hpp src/planet.hpp src/map.hpp .obj/planet.o
	@mkdir -p $(@D)
	$(CXX) -Isrc $(CXXFLAGS) -UNDEBUG $(filter %.cpp %.o,$^) -o $@
.obj/survey-tests: tests/survey.cpp src/map.hpp
	@mkdir -p $(@D)
	$(CXX) -Isrc -std=c++23 -O2 -Wall -Wextra tests/survey.cpp -o $@
.obj/atmosphere-tests: src/atmosphere.hpp
.obj/map-tests: tests/map.cpp src/map.hpp
	@mkdir -p .obj
	$(CXX) $(CPPFLAGS) -std=c++23 -O2 -Wall -Wextra tests/map.cpp -o $@
.obj/online-tests: tests/online.cpp $(filter-out .obj/server.o,$(SERVER_OBJS))
	@mkdir -p $(@D)
	$(CXX) $(NET_FLAGS) $(CXXFLAGS) $^ $(NET_LIBS) -o $@
.obj/council-tests: tests/council.cpp $(WORLD_OBJS) .obj/server/match.o .obj/server/game.o
	@mkdir -p $(@D)
	$(CXX) -Isrc $(CXXFLAGS) -UNDEBUG $^ -o $@
.obj/council-online-tests: tests/council_online.cpp $(filter-out .obj/server.o,$(SERVER_OBJS))
	@mkdir -p $(@D)
	$(CXX) $(NET_FLAGS) $(CXXFLAGS) -UNDEBUG $^ $(NET_LIBS) -o $@
test-server: GlobeServer .obj/online-tests .obj/council-tests .obj/council-online-tests
	.obj/council-online-tests .obj
	.obj/council-tests
	.obj/online-tests .obj
	sh tests/dedicated.sh
WORLD_CHECKS := atmosphere borders planet operations treasury academy dispatch realm dynasty society provinces strategy
$(addprefix .obj/,$(addsuffix -tests,$(WORLD_CHECKS))): .obj/%-tests: tests/%.cpp $(WORLD_OBJS)
	@mkdir -p $(@D)
	$(CXX) -Isrc $(CXXFLAGS) -UNDEBUG $(filter %.cpp %.o,$^) -pthread -o $@
.obj/planet-tests: src/world_map.cpp src/world_map.hpp | .data/earth.map
.obj/realm-tests: | .data/earth.map
.obj/editor-tests: tests/editor.cpp src/editor.cpp src/editor.hpp .obj/planet.o
	@mkdir -p $(@D)
	$(CXX) -Isrc $(CXXFLAGS) -UNDEBUG $(filter %.cpp %.o,$^) -pthread -o $@
test: validate .obj/survey-tests .obj/atmosphere-tests .obj/detail-tests .obj/tile-tests .obj/borders-tests .obj/treasury-tests .obj/operations-tests .obj/academy-tests .obj/dispatch-tests .obj/realm-tests .obj/dynasty-tests .obj/society-tests .obj/provinces-tests .obj/sim-tests .obj/map-tests .obj/planet-tests .obj/editor-tests .obj/strategy-tests test-server
	.obj/survey-tests
	.obj/atmosphere-tests
	.obj/detail-tests
	.obj/tile-tests
	.obj/borders-tests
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
    src/net/online.cpp src/net/online.hpp tests/online.cpp tests/council.cpp tests/council_online.cpp tests/dedicated.sh src/earth_cache.hpp $(foreach module,$(WORLD_MODULES),src/$(module).cpp src/$(module).hpp)
build/globe-server-source.tar.gz: $(SERVER_FILES)
	@mkdir -p $(@D)
	tar -czf $@ --transform='s,^,globe-server/,' $(SERVER_FILES)
