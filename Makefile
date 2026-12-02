# dod3-save-editor -- MIT License.
#
#   make            the Windows program, cross-compiled with MinGW-w64: bin/dod3-save-editor.exe
#   make test       the save-format tests and a headless UI smoke test, built for and run on this machine
#   make package    packages/dod3-save-editor-win64.zip and packages/dod3-save-editor-src.zip
#   make clean
#
# Needs: x86_64-w64-mingw32-g++ / -windres (Debian/Ubuntu: apt install mingw-w64),
# a native g++ for the tests, and cmake (only to embed the fonts).

CROSS     ?= x86_64-w64-mingw32-
WINCXX    ?= $(CROSS)g++
WINDRES   ?= $(CROSS)windres
CXX       ?= g++
CMAKE     ?= cmake

OBJ       := obj
BIN       := bin
EXE       := $(BIN)/dod3-save-editor.exe
FONTS_H   := $(OBJ)/gen/inter_fonts.h
ZERO_H    := $(OBJ)/gen/mascot_sprites.h

IMGUI     := third_party/imgui
IMGUI_SRC := $(IMGUI)/imgui.cpp $(IMGUI)/imgui_draw.cpp $(IMGUI)/imgui_tables.cpp $(IMGUI)/imgui_widgets.cpp \
             $(IMGUI)/backends/imgui_impl_win32.cpp $(IMGUI)/backends/imgui_impl_dx11.cpp
APP_SRC   := src/save_format.cpp src/recovery.cpp src/settings.cpp src/celestial.cpp src/mascot.cpp src/ui_theme.cpp src/ui_editor.cpp \
             src/main_win32.cpp

WINFLAGS  := -std=c++17 -O2 -DNDEBUG -DUNICODE -D_UNICODE -DIMGUI_DISABLE_OBSOLETE_FUNCTIONS \
             -I src -I $(IMGUI) -I $(IMGUI)/backends -I $(OBJ)/gen -I third_party/stb
WARN      := -Wall -Wextra
WINLINK   := -static -static-libgcc -static-libstdc++ -mwindows -municode -s \
             -ld3d11 -ldxgi -ld3dcompiler -lcomdlg32 -lshell32 -ldwmapi -lole32 -luuid -ladvapi32 -limm32 -luser32 -lgdi32

APP_OBJ   := $(patsubst src/%.cpp,$(OBJ)/win/%.o,$(APP_SRC))
IMGUI_OBJ := $(patsubst $(IMGUI)/%.cpp,$(OBJ)/win/imgui/%.o,$(IMGUI_SRC))
RES_OBJ   := $(OBJ)/win/app_res.o

.PHONY: all test test-format test-ui package clean
all: $(EXE)

$(FONTS_H): tools/embed_fonts.cmake $(wildcard third_party/fonts/inter/*.ttf)
	@mkdir -p $(dir $@)
	$(CMAKE) -DSRC_DIR=$(CURDIR) -DOUT=$(CURDIR)/$@ -P tools/embed_fonts.cmake

$(ZERO_H): tools/embed_mascot.cmake $(wildcard assets/mascot/*.png) assets/mascot/sprites_meta.h
	@mkdir -p $(dir $@)
	$(CMAKE) -DSRC_DIR=$(CURDIR) -DOUT=$(CURDIR)/$@ -P tools/embed_mascot.cmake

$(OBJ)/win/mascot.o: $(ZERO_H)
$(OBJ)/win/%.o: src/%.cpp $(wildcard src/*.h) | $(FONTS_H) $(ZERO_H)
	@mkdir -p $(dir $@)
	$(WINCXX) $(WINFLAGS) $(WARN) -c $< -o $@

$(OBJ)/win/imgui/%.o: $(IMGUI)/%.cpp
	@mkdir -p $(dir $@)
	$(WINCXX) $(WINFLAGS) -w -c $< -o $@

$(RES_OBJ): assets/app.rc assets/app.ico assets/app.manifest
	@mkdir -p $(dir $@)
	$(WINDRES) -I assets $< -O coff -o $@

$(EXE): $(APP_OBJ) $(IMGUI_OBJ) $(RES_OBJ)
	@mkdir -p $(dir $@)
	$(WINCXX) $^ -o $@ $(WINLINK)

# The tests use a real save at tests/data/PAYLOAD when there is one
# (it is not part of the source package); the rest run regardless.
$(BIN)/test_save_format: tests/test_save_format.cpp src/save_format.cpp src/save_format.h src/recovery.cpp src/recovery.h
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 -O1 $(WARN) -I src -DDOD3_TEST_DATA_DIR='"$(CURDIR)/tests/data"' tests/test_save_format.cpp src/save_format.cpp src/recovery.cpp -o $@

test: test-format test-lang test-ui

test-format: $(BIN)/test_save_format
	./$(BIN)/test_save_format

$(BIN)/test_lang: tests/test_lang.cpp src/lang.h
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 -O1 $(WARN) -I src tests/test_lang.cpp -o $@

.PHONY: test-lang
test-lang: $(BIN)/test_lang
	./$(BIN)/test_lang

# The editor panel run headless through every tab, size, DPI and language;
# any Dear ImGui assert fails it.
SMOKE_SRC := $(IMGUI)/imgui.cpp $(IMGUI)/imgui_draw.cpp $(IMGUI)/imgui_tables.cpp $(IMGUI)/imgui_widgets.cpp \
             src/save_format.cpp src/recovery.cpp src/settings.cpp src/celestial.cpp src/mascot.cpp src/ui_theme.cpp src/ui_editor.cpp \
             tests/ui_smoke.cpp
$(BIN)/ui_smoke: $(SMOKE_SRC) $(wildcard src/*.h) tests/smoke_assert.h $(ZERO_H) | $(FONTS_H)
	@mkdir -p $(dir $@)
	$(CXX) -std=c++17 -O1 -w -I src -I $(IMGUI) -I $(OBJ)/gen -I third_party/stb -include tests/smoke_assert.h $(SMOKE_SRC) -o $@

test-ui: $(BIN)/ui_smoke
	./$(BIN)/ui_smoke $(wildcard tests/data/PAYLOAD)

package:
	sh tools/package.sh

clean:
	rm -rf $(OBJ) $(BIN)
