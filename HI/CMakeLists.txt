cmake_minimum_required(VERSION 3.10)
project(HI_MOD C)

# Require C11 standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Use pkg-config to find libgpiod
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBGPIOD REQUIRED libgpiod)

file(GLOB HI_SRC CONFIGURE_DEPENDS src/*.c)

add_library(HI_MOD STATIC ${HI_SRC})

target_include_directories(${PROJECT_NAME} 
    PRIVATE 
        ${LIBGPIOD_INCLUDE_DIRS}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)
target_link_directories(${PROJECT_NAME} PRIVATE ${LIBGPIOD_LIBRARY_DIRS})

# Link libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
    ${LIBGPIOD_LIBRARIES}
    pthread
)

if (CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    # # Define the executable
    add_executable(hiMonitor ${HI_SRC})
    target_link_libraries(hiMonitor PRIVATE ${PROJECT_NAME})
    target_compile_definitions(hiMonitor PRIVATE STANDALONE)
endif()
