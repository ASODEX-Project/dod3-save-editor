# dod3-save-editor -- MIT License.
# Turns the Inter TTFs into C arrays (the way dod3-recomp embeds them).
#   cmake -DSRC_DIR=<project root> -DOUT=<header path> -P tools/embed_fonts.cmake
if(NOT SRC_DIR OR NOT OUT)
    message(FATAL_ERROR "usage: cmake -DSRC_DIR=<root> -DOUT=<header> -P embed_fonts.cmake")
endif()
set(_h "/* Generated from third_party/fonts/inter by tools/embed_fonts.cmake. Inter: SIL OFL 1.1. */\n#pragma once\n")
foreach(_font Inter-Regular Inter-SemiBold InterDisplay-Bold)
    file(READ "${SRC_DIR}/third_party/fonts/inter/${_font}.ttf" _hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
    string(MAKE_C_IDENTIFIER "${_font}" _id)
    string(APPEND _h "static const unsigned char kFont_${_id}[] = {${_bytes}};\n")
endforeach()
file(WRITE "${OUT}.tmp" "${_h}")
file(COPY_FILE "${OUT}.tmp" "${OUT}" ONLY_IF_DIFFERENT)
file(REMOVE "${OUT}.tmp")
