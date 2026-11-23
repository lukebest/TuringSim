cmake_minimum_required(VERSION 3.14)

# Transaction-level DV200 memory-side models: COC, HomeAgent, the HA's
# L2Buffer and the HBM behind the HA's DMCs. Built as a subdirectory of noc-simulator, which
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
    src/homeagent/HomeAgent.cpp
    src/l2buffer/L2BufferConfig.cpp
    src/l2buffer/l2b/BankScheduler.cpp
    src/l2buffer/l2b/ReadPipe.cpp
    src/l2buffer/L2Buffer.cpp
    src/hbm/HbmConfig.cpp
    src/hbm/dmc/BankState.cpp
    src/hbm/dmc/Refresh.cpp
    src/hbm/dmc/Dmc.cpp
    src/hbm/Tdm.cpp
    src/hbm/Hbm.cpp
    src/interleave/IPoly.cpp
    src/interleave/InterleaveConfig.cpp
    src/interleave/DawModes.cpp
    src/interleave/Interleaver.cpp)

target_include_directories(memsim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(memsim PUBLIC noc_fabric)
target_compile_features(memsim PUBLIC cxx_std_17)
if(NOT MSVC)
    target_compile_options(memsim PRIVATE -Wall -Wextra -Wpedantic)
endif()
