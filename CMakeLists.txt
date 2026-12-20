cmake_minimum_required(VERSION 3.22)
project(RiffStorm VERSION 2.0.0 LANGUAGES CXX)
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Use MSVC para Windows x64")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(RUNTIME "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${RUNTIME}")
add_compile_options(/utf-8 /EHsc /MP /wd4244 /wd4267 /wd4305)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN SDL_MAIN_HANDLED _CRT_SECURE_NO_WARNINGS)

add_library(SDL2 SHARED IMPORTED)
set_target_properties(SDL2 PROPERTIES
  IMPORTED_IMPLIB "${PROJECT_SOURCE_DIR}/third_party/SDL2/lib/SDL2.lib"
  IMPORTED_LOCATION "${PROJECT_SOURCE_DIR}/third_party/SDL2/lib/SDL2.dll"
  INTERFACE_INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/third_party/SDL2/include")

add_library(RiffRhythm SHARED src/bridge/riff.cpp)
target_compile_definitions(RiffRhythm PRIVATE RIFF_BUILD)
add_library(riff_audio STATIC src/audio/audio.cpp)
target_include_directories(riff_audio PUBLIC third_party)
add_library(riff_core INTERFACE)
target_include_directories(riff_core INTERFACE src/core src/ui src/game src/audio)
target_link_libraries(riff_core INTERFACE riff_audio SDL2 gdiplus comdlg32 shell32)

add_custom_target(resources ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${RUNTIME}/Musicas"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/assets/Arte" "${RUNTIME}/Arte"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/third_party/licenses" "${RUNTIME}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL2>" "${PROJECT_SOURCE_DIR}/docs/LEIA-ME.txt" "${RUNTIME}"
  COMMAND ${CMAKE_COMMAND} "-DROOT=${PROJECT_SOURCE_DIR}" "-DDEST=${RUNTIME}" -P "${PROJECT_SOURCE_DIR}/cmake/demo.cmake"
  COMMAND ${CMAKE_COMMAND} "-DROOT=${PROJECT_SOURCE_DIR}" "-DDEST=${RUNTIME}" -P "${PROJECT_SOURCE_DIR}/cmake/analysis.cmake"
  VERBATIM)

function(riff_app name source)
  add_executable(${name} WIN32 ${source})
  target_link_libraries(${name} PRIVATE riff_core)
  add_dependencies(${name} resources)
endfunction()
riff_app(RiffStorm src/game/jogo.cpp)
riff_app(RiffStormEditor src/editor/editor.cpp)
include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()

# Distribute only the original demo. Never package a player's runtime directory.
install(TARGETS RiffStorm RiffStormEditor RUNTIME DESTINATION .)
install(FILES "$<TARGET_FILE:SDL2>" docs/LEIA-ME.txt DESTINATION .)
install(DIRECTORY third_party/licenses/ DESTINATION .)
install(DIRECTORY assets/Arte DESTINATION .)
install(DIRECTORY assets/Asfalto DESTINATION Musicas)
install(FILES tools/analysis/chart.py tools/analysis/fingering.py tools/analysis/import_song.py
              tools/analysis/separate.py tools/analysis/requirements.txt
              tools/analysis/Instalar.cmd DESTINATION IA)
