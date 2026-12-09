cmake_minimum_required(VERSION 3.14)

# Transaction-level DV200 AI Core model. Built as a subdirectory of
# noc-simulator, which must define the `noc_fabric` target first.
project(coresim LANGUAGES CXX)

if(NOT TARGET noc_fabric)
    message(FATAL_ERROR "coresim needs the noc_fabric target; add it via noc-simulator (CORESIM_DIR)")
endif()

add_library(coresim STATIC
    src/CoreParams.cpp
    src/TaskTable.cpp
    src/Dispatcher.cpp
    src/CoreConfig.cpp
    src/Pipeline.cpp
    src/Biu.cpp
    src/AiCore.cpp
    src/StimCore.cpp)

target_include_directories(coresim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(coresim PUBLIC noc_fabric)
target_compile_features(coresim PUBLIC cxx_std_17)
if(NOT MSVC)
    target_compile_options(coresim PRIVATE -Wall -Wextra -Wpedantic)
endif()
