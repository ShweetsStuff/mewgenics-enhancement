cmake_minimum_required(VERSION 3.20)
project(mewgenics-enhancement C CXX)

set(CMAKE_CXX_STANDARD 20)
set(MOD_NAME mewgenics-enhancement)

file(GLOB MINHOOK_SOURCES external/minhook/src/*.c external/minhook/src/hde/hde64.c)
add_library(minhook STATIC ${MINHOOK_SOURCES})
target_include_directories(minhook PUBLIC external/minhook/include)

# Builds a static, stripped DLL and swaps it into place by rename, so a running game keeps its loaded copy.
function(game_dll_add target destination)
    add_library(${target} SHARED ${ARGN})
    set_target_properties(${target} PROPERTIES PREFIX "" RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/link)
    target_link_libraries(${target} PRIVATE minhook)
    target_compile_options(${target} PRIVATE -fno-exceptions -fno-rtti)
    target_link_options(${target} PRIVATE -static -static-libgcc -static-libstdc++ -s)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${destination}
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${target}> ${destination}/${target}.dll.new
        COMMAND ${CMAKE_COMMAND} -E rename ${destination}/${target}.dll.new ${destination}/${target}.dll)
endfunction()

set(MOD_DIR ${CMAKE_BINARY_DIR}/${MOD_NAME})
file(GLOB MOD_SOURCES CONFIGURE_DEPENDS src/*.cpp)
game_dll_add(${MOD_NAME} ${MOD_DIR} ${MOD_SOURCES})
set(MINHOOK_LICENSE ${CMAKE_SOURCE_DIR}/external/minhook/LICENSE.txt)
add_custom_target(mod_data ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/mod ${MOD_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy ${MINHOOK_LICENSE} ${MOD_DIR}/MinHook-LICENSE.txt)

# A clean zip for publishing: the mod files, DLL and licenses only, never the log, saved state or edited settings
# a played build folder picks up.
set(RELEASE_DIR ${CMAKE_BINARY_DIR}/release)
add_custom_target(release
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${RELEASE_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/mod ${RELEASE_DIR}/${MOD_NAME}
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${MOD_NAME}> ${RELEASE_DIR}/${MOD_NAME}/${MOD_NAME}.dll
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/LICENSE ${RELEASE_DIR}/${MOD_NAME}/LICENSE.txt
    COMMAND ${CMAKE_COMMAND} -E copy ${MINHOOK_LICENSE} ${RELEASE_DIR}/${MOD_NAME}/MinHook-LICENSE.txt
    COMMAND ${CMAKE_COMMAND} -E chdir ${RELEASE_DIR} ${CMAKE_COMMAND} -E tar cf ${MOD_NAME}.zip --format=zip ${MOD_NAME}
    DEPENDS ${MOD_NAME})
