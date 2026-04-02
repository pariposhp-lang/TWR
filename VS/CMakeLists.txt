cmake_minimum_required(VERSION 3.10)
project(VideoStreamer)

file(GLOB VS_SRC CONFIGURE_DEPENDS src/*.cpp)
find_package(OpenCV REQUIRED core imgproc highgui)

add_library(VS_MOD)

if (CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    add_executable(VideoStreamer src/VideoStreamerCore.c)
    target_link_libraries(VideoStreamer PRIVATE VS_MOD)
    target_compile_definitions(VideoStreamer PRIVATE STANDALONE)
endif()

target_sources(VS_MOD PRIVATE ${VS_SRC})

target_include_directories(VS_MOD 
    PRIVATE
        ${OpenCV_INCLUDE_DIRS}
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

target_link_libraries(VS_MOD PRIVATE ${OpenCV_LIBS})
