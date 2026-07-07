cmake_minimum_required(VERSION 3.16)

project(ReactorNet LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

file(GLOB_RECURSE REACTORNET_SRC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)

add_executable(ReactorNet
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
    ${REACTORNET_SRC}
)

target_include_directories(ReactorNet PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(ReactorNet PRIVATE
    Threads::Threads
)

if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/wwwroot)
    add_custom_command(TARGET ReactorNet POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_CURRENT_SOURCE_DIR}/wwwroot
                $<TARGET_FILE_DIR:ReactorNet>/wwwroot
    )
endif()