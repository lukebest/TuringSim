cmake_minimum_required(VERSION 3.14)

# Transaction-level DV200 memory-side models: COC and HomeAgent (the HA's
# L2Buffer and DMC/HBM are stubs behind IL2Buffer / IDmc until those models
# exist). Built as a subdirectory of noc-simulator, which
# must define the `noc_fabric` target first.
project(memsim LANGUAGES CXX)

if(NOT TARGET noc_fabric)
    message(FATAL_ERROR "memsim needs the noc_fabric target; add it via noc-simulator (MEMSIM_DIR)")
endif()

add_library(memsim STATIC
    src/MemParams.cpp
    src/coc/CocConfig.cpp
    src/coc/coalesce/LockTable.cpp
    src/coc/coalesce/RateLimiter.cpp
    src/coc/CoalesceBuffer.cpp
    src/coc/Coc.cpp
    src/homeagent/HaConfig.cpp
    src/homeagent/ha/LockTable.cpp
    src/homeagent/ha/TagDir.cpp
    src/homeagent/L2BufferStub.cpp
    src/homeagent/DmcStub.cpp
    src/homeagent/HomeAgent.cpp)

target_include_directories(memsim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(memsim PUBLIC noc_fabric)
target_compile_features(memsim PUBLIC cxx_std_17)
if(NOT MSVC)
    target_compile_options(memsim PRIVATE -Wall -Wextra -Wpedantic)
endif()
