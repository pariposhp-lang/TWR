
cmake_minimum_required(VERSION 3.12)
project(REMOTE_MOD)

set(CMAKE_CXX_STANDARD 17)

# Boost and other dependencies
find_package(Boost REQUIRED COMPONENTS system)

file(GLOB REMOTE_SRC CONFIGURE_DEPENDS src/*.cpp)
add_library(${PROJECT_NAME} STATIC ${REMOTE_SRC})


if (CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    add_executable(remoteControl src/rcCore.c)
    target_link_libraries(remoteControl PRIVATE ${PROJECT_NAME})
    target_compile_definitions(remoteControl PRIVATE STANDALONE)
endif()

target_include_directories(${PROJECT_NAME} 
    PRIVATE 
        ${Boost_INCLUDE_DIRS}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

