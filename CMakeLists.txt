# dod3-save-editor -- MIT License.
#
# Windows (MSVC or MinGW):     cmake -B obj && cmake --build obj --config Release
# Cross from Linux (MinGW-w64): cmake -B obj -DCMAKE_TOOLCHAIN_FILE=tools/mingw-w64.cmake && cmake --build obj
# Tests only (any platform):    cmake -B obj-tests && cmake --build obj-tests && ctest --test-dir obj-tests
cmake_minimum_required(VERSION 3.21)
project(dod3-save-editor VERSION 1.3.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# The save format: pure C++17, usable anywhere (dod3-recomp can link just this)
add_library(dod3_save_format STATIC src/save_format.cpp src/save_format.h src/recovery.cpp src/recovery.h)
target_include_directories(dod3_save_format PUBLIC src)

# Tests
enable_testing()
add_executable(test_save_format tests/test_save_format.cpp)
target_link_libraries(test_save_format PRIVATE dod3_save_format)
target_compile_definitions(test_save_format PRIVATE DOD3_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
add_test(NAME save_format COMMAND test_save_format)

add_executable(test_lang tests/test_lang.cpp)
target_include_directories(test_lang PRIVATE src)
add_test(NAME lang COMMAND test_lang)

# The editor panel, headless (no window, no GPU): every tab, size, DPI and language
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)
set(GEN_DIR ${CMAKE_BINARY_DIR}/gen)
file(GLOB _ttfs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/inter/*.ttf)
add_custom_command(
    OUTPUT ${GEN_DIR}/inter_fonts.h
    COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUT=${GEN_DIR}/inter_fonts.h
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_fonts.cmake
    DEPENDS ${_ttfs} ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_fonts.cmake
    COMMENT "Embedding Inter")
add_custom_target(inter_fonts DEPENDS ${GEN_DIR}/inter_fonts.h)
add_custom_command(
    OUTPUT ${GEN_DIR}/mascot_sprites.h
    COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUT=${GEN_DIR}/mascot_sprites.h
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_mascot.cmake
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/mascot/zero_atlas.png
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/mascot/bloom_atlas.png
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/mascot/zero_pixel.png
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/mascot/bloom_pixel.png
            ${CMAKE_CURRENT_SOURCE_DIR}/assets/mascot/sprites_meta.h
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_mascot.cmake
    COMMENT "Embedding mascot sprites")
add_custom_target(mascot_sprites DEPENDS ${GEN_DIR}/mascot_sprites.h)
set(IMGUI_CORE ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp)
add_executable(ui_smoke tests/ui_smoke.cpp src/ui_editor.cpp src/ui_theme.cpp src/settings.cpp src/celestial.cpp src/mascot.cpp ${IMGUI_CORE})
add_dependencies(ui_smoke inter_fonts mascot_sprites)
target_include_directories(ui_smoke PRIVATE src ${IMGUI_DIR} ${GEN_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb)
target_link_libraries(ui_smoke PRIVATE dod3_save_format)
if(MSVC)
    target_compile_options(ui_smoke PRIVATE /utf-8 /FI${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_assert.h)
else()
    target_compile_options(ui_smoke PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_assert.h)
endif()
add_test(NAME ui_smoke COMMAND ui_smoke)

if(WIN32)
    add_executable(dod3-save-editor WIN32
        src/main_win32.cpp src/ui_editor.cpp src/ui_theme.cpp src/settings.cpp src/celestial.cpp src/mascot.cpp
        ${IMGUI_CORE}
        ${IMGUI_DIR}/backends/imgui_impl_win32.cpp ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
        assets/app.rc)
    add_dependencies(dod3-save-editor inter_fonts mascot_sprites)
    target_include_directories(dod3-save-editor PRIVATE src ${IMGUI_DIR} ${IMGUI_DIR}/backends ${GEN_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb)
    target_compile_definitions(dod3-save-editor PRIVATE UNICODE _UNICODE IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
    target_link_libraries(dod3-save-editor PRIVATE dod3_save_format d3d11 dxgi d3dcompiler comdlg32 shell32 dwmapi ole32 uuid imm32 advapi32)
    if(MSVC)
        target_compile_options(dod3-save-editor PRIVATE /utf-8)
        target_compile_options(dod3_save_format PRIVATE /utf-8)
        set_property(TARGET dod3-save-editor PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")   # static CRT
        set_property(TARGET dod3_save_format PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
        target_link_options(dod3-save-editor PRIVATE /MANIFEST:NO /ENTRY:wWinMainCRTStartup)
    else()
        target_link_options(dod3-save-editor PRIVATE -static -static-libgcc -static-libstdc++ -municode -s)
    endif()
endif()
