# dod3-save-editor -- MIT License.
# Embeds the mascot sprite atlases (made by tools/cut_sprites.py) and
# sprites_meta.h as obj/gen/mascot_sprites.h.
#   cmake -DSRC_DIR=<root> -DOUT=<header path> -P tools/embed_mascot.cmake
if(NOT SRC_DIR OR NOT OUT)
    message(FATAL_ERROR "usage: cmake -DSRC_DIR=<root> -DOUT=<header> -P embed_mascot.cmake")
endif()
set(_dir "${SRC_DIR}/assets/mascot")
file(READ "${_dir}/sprites_meta.h" _h)
string(APPEND _h "\n/* Sprite art: Zero fan art and Bloom by FaaSNER. */\n")
foreach(_pair "zero_atlas:kZeroAtlasPng" "bloom_atlas:kBloomAtlasPng" "zero_pixel:kZeroPixelPng" "bloom_pixel:kBloomPixelPng")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _file)
    list(GET _p 1 _sym)
    file(READ "${_dir}/${_file}.png" _hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
    string(APPEND _h "static const unsigned char ${_sym}[] = {${_bytes}};\n")
endforeach()
file(WRITE "${OUT}.tmp" "${_h}")
file(COPY_FILE "${OUT}.tmp" "${OUT}" ONLY_IF_DIFFERENT)
file(REMOVE "${OUT}.tmp")
