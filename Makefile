.DEFAULT_GOAL := all
.DELETE_ON_ERROR:

SHELL := sh
CC = gcc
CXX = g++
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O3 -DNDEBUG
CXXFLAGS ?= -O3 -DNDEBUG

build_dir := build/make
cimgui_version := 1.92.5

empty :=
space := $(empty) $(empty)
escape_path = $(subst $(space),\$(space),$(1))

ifeq ($(strip $(CIMGUI_DIR)),)
cimgui_dir := build/deps/cimgui-$(cimgui_version)
cimgui_ready := $(cimgui_dir)/.make-ready
else
cimgui_dir := $(subst \,/,$(CIMGUI_DIR))
endif
cimgui_path := $(call escape_path,$(cimgui_dir))
imgui_dir := $(cimgui_dir)/imgui

ifeq ($(OS),Windows_NT)
target := $(build_dir)/mechanics.exe
platform_ldflags := -static-libstdc++ -static-libgcc
else
target := $(build_dir)/mechanics
platform_ldlibs := -lm
endif

ifneq ($(strip $(SDL3_SDK)),)
sdl3_sdk := $(subst \,/,$(SDL3_SDK))
sdl3_include := $(sdl3_sdk)/include
ifeq ($(wildcard $(call escape_path,$(sdl3_include)/SDL3/SDL.h)),)
# The flat Windows SDK needs the SDL3/ directory expected by both projects.
sdl3_flat_headers := $(subst $(sdl3_include)/,,$(wildcard $(call escape_path,$(sdl3_include))/*.h))
sdl3_headers := $(addprefix $(build_dir)/sdk/SDL3/,$(sdl3_flat_headers))
sdl3_cppflags := -isystem "$(build_dir)/sdk"
else
sdl3_cppflags := -isystem "$(sdl3_include)"
endif
ifneq ($(wildcard $(call escape_path,$(sdl3_sdk)/lib/libSDL3.dll.a)),)
sdl3_library := $(sdl3_sdk)/lib/libSDL3.dll.a
sdl3_dll := $(sdl3_sdk)/bin/SDL3.dll
else
sdl3_library := $(sdl3_sdk)/SDL3.lib
sdl3_dll := $(sdl3_sdk)/SDL3.dll
endif
sdl3_ldlibs := "$(sdl3_library)"
else
sdl3_cppflags := $(shell $(PKG_CONFIG) --cflags sdl3 2>/dev/null)
sdl3_ldlibs := $(shell $(PKG_CONFIG) --libs sdl3 2>/dev/null)
sdl3_check := check-sdl3
ifeq ($(OS),Windows_NT)
# Windows pkg-config 0.34 can encode spaces as byte 0xFB in variable values.
sdl3_prefix := $(shell $(PKG_CONFIG) --variable=prefix sdl3 2>/dev/null | tr '\373' ' ')
ifneq ($(sdl3_prefix),)
sdl3_dll := $(wildcard $(call escape_path,$(sdl3_prefix)/bin/SDL3.dll))
endif
endif
endif

ifneq ($(sdl3_dll),)
runtime := $(build_dir)/SDL3.dll
endif

app_sources := src/main.c src/physics/physics.c src/game/game.c src/game/graphics.c src/game/experiment.c
imgui_sources := cimgui.cpp imgui/imgui.cpp imgui/imgui_draw.cpp imgui/imgui_widgets.cpp \
                 imgui/imgui_tables.cpp imgui/imgui_demo.cpp imgui/backends/imgui_impl_sdl3.cpp \
                 imgui/backends/imgui_impl_sdlrenderer3.cpp
app_objects := $(addprefix $(build_dir)/,$(app_sources:.c=.o))
imgui_objects := $(addprefix $(build_dir)/cimgui/,$(imgui_sources:.cpp=.o))
objects := $(app_objects) $(imgui_objects)

.PHONY: all clean check-sdl3
all: $(target) $(runtime)

$(target): $(objects) $(call escape_path,$(sdl3_library))
	$(CXX) $(LDFLAGS) $(platform_ldflags) -o "$@" $(objects) $(sdl3_ldlibs) $(platform_ldlibs) $(LDLIBS)

$(build_dir)/src/%.o: src/%.c Makefile | $(sdl3_check) $(sdl3_headers) $(cimgui_ready)
	@mkdir -p "$(@D)"
	$(CC) $(CPPFLAGS) $(sdl3_cppflags) -isystem "$(cimgui_dir)" -DCIMGUI_NO_EXPORT \
		$(CFLAGS) -std=c99 -Wall -Wextra -Wpedantic -Wconversion -MD -MP -c "$<" -o "$@"

$(build_dir)/cimgui/%.o: $(cimgui_path)/%.cpp Makefile | $(sdl3_check) $(sdl3_headers)
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(sdl3_cppflags) -I"$(cimgui_dir)" -I"$(imgui_dir)" \
		-DCIMGUI_NO_EXPORT -DIMGUI_DISABLE_OBSOLETE_FUNCTIONS '-DIMGUI_IMPL_API=extern "C"' \
		$(CXXFLAGS) -std=gnu++11 -MD -MP -c "$<" -o "$@"

$(build_dir)/src/game/graphics.o: $(cimgui_path)/cimgui.h

ifneq ($(cimgui_ready),)
$(addprefix $(cimgui_path)/,$(imgui_sources) cimgui.h): | $(cimgui_ready)

$(cimgui_ready): | $(sdl3_check)
	@if [ ! -d "$(@D)/.git" ]; then \
		git clone --branch $(cimgui_version) --depth 1 https://github.com/cimgui/cimgui.git "$(@D)"; \
	fi
	git -C "$(@D)" submodule update --init --depth 1
	@touch "$@"
endif

ifneq ($(sdl3_headers),)
$(build_dir)/sdk/SDL3/%.h: $(call escape_path,$(sdl3_include))/%.h | $(build_dir)/sdk/SDL3
	@cp "$<" "$@"

$(build_dir)/sdk/SDL3:
	@mkdir -p "$@"
endif

ifneq ($(runtime),)
$(runtime): $(call escape_path,$(sdl3_dll))
	@mkdir -p "$(@D)"
	cp "$<" "$@"
endif

check-sdl3:
	@$(PKG_CONFIG) --atleast-version=3.2 sdl3 || { \
		printf '%s\n' 'SDL3 3.2+ development files are required. Set PKG_CONFIG_PATH or SDL3_SDK.' >&2; \
		exit 1; \
	}

clean:
	rm -rf "$(build_dir)"

-include $(objects:.o=.d)
