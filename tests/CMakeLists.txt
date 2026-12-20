# Exercise the built binaries in a disposable directory. The editor writes a test song.
foreach(app IN ITEMS RiffStorm RiffStormEditor)
  add_test(NAME ${app}.smoke COMMAND ${CMAKE_COMMAND}
    "-DAPP=${app}" "-DSRC=$<TARGET_FILE_DIR:${app}>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/smoke-${app}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/smoke.cmake")
  set_tests_properties(${app}.smoke PROPERTIES TIMEOUT 130)
endforeach()
add_executable(gesture_test gestures.cpp)
target_link_libraries(gesture_test PRIVATE riff_core)
add_test(NAME controller.gestures COMMAND gesture_test)
add_executable(sound_test sound.cpp)
target_link_libraries(sound_test PRIVATE riff_core)
add_test(NAME audio.stems COMMAND sound_test)
add_executable(library_test library.cpp)
target_link_libraries(library_test PRIVATE riff_core)
add_dependencies(library_test resources)
add_test(NAME charts.playthrough COMMAND library_test "$<TARGET_FILE_DIR:RiffStorm>")
