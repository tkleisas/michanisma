set(MICH_THIRD_PARTY ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)

add_library(mich_ogg STATIC
    ${MICH_THIRD_PARTY}/ogg/src/bitwise.c
    ${MICH_THIRD_PARTY}/ogg/src/framing.c)
target_include_directories(mich_ogg PUBLIC ${MICH_THIRD_PARTY}/ogg/include
    PRIVATE ${MICH_THIRD_PARTY}/ogg/src)
set_target_properties(mich_ogg PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)

add_library(mich_vorbis STATIC
    ${MICH_THIRD_PARTY}/vorbis/lib/mdct.c
    ${MICH_THIRD_PARTY}/vorbis/lib/smallft.c
    ${MICH_THIRD_PARTY}/vorbis/lib/block.c
    ${MICH_THIRD_PARTY}/vorbis/lib/envelope.c
    ${MICH_THIRD_PARTY}/vorbis/lib/window.c
    ${MICH_THIRD_PARTY}/vorbis/lib/lsp.c
    ${MICH_THIRD_PARTY}/vorbis/lib/lpc.c
    ${MICH_THIRD_PARTY}/vorbis/lib/analysis.c
    ${MICH_THIRD_PARTY}/vorbis/lib/synthesis.c
    ${MICH_THIRD_PARTY}/vorbis/lib/psy.c
    ${MICH_THIRD_PARTY}/vorbis/lib/info.c
    ${MICH_THIRD_PARTY}/vorbis/lib/floor1.c
    ${MICH_THIRD_PARTY}/vorbis/lib/floor0.c
    ${MICH_THIRD_PARTY}/vorbis/lib/res0.c
    ${MICH_THIRD_PARTY}/vorbis/lib/mapping0.c
    ${MICH_THIRD_PARTY}/vorbis/lib/registry.c
    ${MICH_THIRD_PARTY}/vorbis/lib/codebook.c
    ${MICH_THIRD_PARTY}/vorbis/lib/sharedbook.c
    ${MICH_THIRD_PARTY}/vorbis/lib/lookup.c
    ${MICH_THIRD_PARTY}/vorbis/lib/bitrate.c
    ${MICH_THIRD_PARTY}/vorbis/lib/vorbisenc.c)
target_include_directories(mich_vorbis PUBLIC
    ${MICH_THIRD_PARTY}/vorbis/include
    PRIVATE ${MICH_THIRD_PARTY}/vorbis/lib
    ${MICH_THIRD_PARTY}/ogg/include)
target_link_libraries(mich_vorbis PUBLIC mich_ogg)
set_target_properties(mich_vorbis PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(mich_vorbis PRIVATE -Wno-unused-parameter)
    target_compile_options(mich_ogg PRIVATE -Wno-unused-parameter)
endif()

add_library(mich_core STATIC
    src/engine.cpp
    src/io/audio_file.cpp
    src/project.cpp
    src/project_library.cpp
    src/export.cpp
    src/ui/canvas.cpp
    src/ui/screen.cpp)

target_include_directories(mich_core PUBLIC include ${MICH_GENERATED_DIR})
target_include_directories(mich_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)
target_compile_features(mich_core PUBLIC cxx_std_20)
target_link_libraries(mich_core PUBLIC mich_vorbis)
set_target_properties(mich_core mich_vorbis mich_ogg PROPERTIES
    POSITION_INDEPENDENT_CODE ON)

if(BASH_PROGRAM)
    add_custom_target(mich_version_header ALL
        COMMAND ${BASH_PROGRAM} ${MICH_VERSION_SCRIPT}
                --header ${MICH_GENERATED_DIR}/mich/version.hpp
        BYPRODUCTS ${MICH_GENERATED_DIR}/mich/version.hpp
        VERBATIM)
    add_dependencies(mich_core mich_version_header)
endif()
