cmake_minimum_required(VERSION 3.16)
project(heic_viewer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(wxWidgets REQUIRED COMPONENTS core base)
include(${wxWidgets_USE_FILE})

add_executable(heic_viewer
    src/main.cpp
)

target_include_directories(heic_viewer PRIVATE
    ${wxWidgets_INCLUDE_DIRS}
)

target_compile_definitions(heic_viewer PRIVATE
    ${wxWidgets_DEFINITIONS}
)

target_compile_options(heic_viewer PRIVATE
    ${wxWidgets_CXX_FLAGS}
)

target_link_libraries(heic_viewer PRIVATE
    ${wxWidgets_LIBRARIES}
    ${CMAKE_DL_LIBS}
)

if(WIN32)
    target_link_options(heic_viewer PRIVATE /SUBSYSTEM:WINDOWS)
endif()
