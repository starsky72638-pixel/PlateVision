cmake_minimum_required(VERSION 3.21)
project(PlateVision LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT MSVC)
  message(FATAL_ERROR "Select a Windows MSVC x64 kit.")
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Concurrent)
find_package(OpenCV 4 REQUIRED)
add_executable(PlateVision src/main.cpp src/Workbench.cpp src/Pipeline.cpp
  src/PlateDetection.cpp src/PlatePreprocess.cpp src/CharacterRecognition.cpp
  src/CharacterSegmentation.cpp src/FeatureExtraction.cpp src/Common.cpp)
target_include_directories(PlateVision PRIVATE include ${OpenCV_INCLUDE_DIRS})
target_compile_definitions(PlateVision PRIVATE NOMINMAX PLATE_QT UNICODE _UNICODE)
target_compile_options(PlateVision PRIVATE /utf-8 /permissive-)
target_link_libraries(PlateVision PRIVATE Qt6::Widgets Qt6::Concurrent ${OpenCV_LIBS} gdi32 user32)
get_target_property(qmake Qt6::qmake IMPORTED_LOCATION)
get_filename_component(qt_bin "${qmake}" DIRECTORY)
add_custom_command(TARGET PlateVision POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/templates" "$<TARGET_FILE_DIR:PlateVision>/templates"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:opencv_world>" "$<TARGET_FILE_DIR:PlateVision>"
  COMMAND "${qt_bin}/windeployqt.exe" --no-translations --no-compiler-runtime "$<TARGET_FILE:PlateVision>"
  VERBATIM)
enable_testing()
find_package(Python3 3.10 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME metrics COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tools/test_evaluate.py")
  add_test(NAME integration COMMAND ${Python3_EXECUTABLE} "${CMAKE_SOURCE_DIR}/tests/integration.py" "$<TARGET_FILE:PlateVision>")
endif()
add_test(NAME qt_preview COMMAND PlateVision --preview "${CMAKE_SOURCE_DIR}/tests/fixtures/synthetic-8.png" "${CMAKE_BINARY_DIR}/preview.png")
set_tests_properties(qt_preview PROPERTIES TIMEOUT 30)

