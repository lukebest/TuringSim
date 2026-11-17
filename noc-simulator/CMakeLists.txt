cmake_minimum_required(VERSION 3.14)

project(Simulator VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Default build type to Release if not specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel")
endif()

# Find OpenMP for parallel execution
find_package(OpenMP)
if(OpenMP_CXX_FOUND)
    message(STATUS "OpenMP found - parallel repeats enabled")
else()
    message(STATUS "OpenMP not found - repeats will run sequentially")
endif()

# Explicit source file listing (CMake best practice over GLOB)
set(SIMULATOR_SOURCES
    #src/tmpMain.cpp
    src/main.cpp
    src/ConfigParser.cpp
    #    src/Packet.cpp
    #    src/PacketScheduler.cpp
    src/protocols/CHIProtocol.cpp
    src/protocols/ReqRepProtocol.cpp
    src/protocols/RequestProtocol.cpp
    src/protocols/TraceProtocol.cpp
    src/protocols/FabricProtocol.cpp
    # src/protocols/RTTProtocol.cpp

    src/Simulator.cpp
    src/arbiters/DirectionalArbiter.cpp
    src/arbiters/MinimumAverageArbiter.cpp

    # Core->MC traffic patterns
    src/generators/coreToMc/RateWithFixedCyclesGenerator.cpp
    src/generators/coreToMc/RateWithFixedPacketsGenerator.cpp
    src/generators/coreToMc/RateWithFixedPacketsReadProbabilityGenerator.cpp
    src/generators/coreToMc/CoreToMcPermutationGenerator.cpp
    # All-to-all traffic patterns
    src/generators/allToAll/AllToAllReadProbabilityGenerator.cpp
    src/generators/allToAll/PermutationGenerator.cpp
    src/generators/allToAll/TransposeGenerator.cpp
    src/generators/allToAll/BitReversalGenerator.cpp
    src/generators/allToAll/TornadoGenerator.cpp

    src/routingAlgorithms/DijkstraRouting.cpp
    src/routingAlgorithms/DijkstraRoutingUpdateWeights.cpp
    src/routingAlgorithms/BestEffortXYRouting.cpp

    src/graphs/Graph.cpp
    src/graphs/TileGraph.cpp
    src/graphs/Mesh.cpp
    src/graphs/Torus.cpp
    #    src/SimulationReporter.cpp
    #    src/SimulationRunner.cpp

    # src/TopologyGenerator.cpp
    # src/ProcessingElement.cpp
    # src/Router.cpp
    # src/Link.cpp
    #    src/TopologyHelpers.cpp
    #    src/Traffic.cpp
    #    src/TrafficGenerator.cpp
    #    src/TrafficLoader.cpp
    src/Utils.cpp
    #    src/DataToCollect.h

    # Composable fabric layer (topology independent)
    src/fabric/Kernel.cpp
    src/fabric/Endpoint.cpp
    src/fabric/Fabric.cpp

    # Multi-ring topology (graphs/ring): static description + timing engine
    src/graphs/ring/PortConfig.cpp
    src/graphs/ring/Ring.cpp
    src/graphs/ring/MultiRing.cpp
    src/graphs/ring/MultiDieTopology.cpp
    src/graphs/ring/NetworkInterface.cpp
    src/graphs/ring/RingNet.cpp
    src/graphs/ring/Bridge.cpp
    src/graphs/ring/InterDieLink.cpp
    src/graphs/ring/DieEngine.cpp
    src/graphs/ring/MultiRingFabric.cpp
    src/graphs/ring/policies/Mechanisms.cpp
    src/graphs/GraphFabric.cpp

    # Reference node models (depend on fabric/ only)
    src/endpoints/Endpoints.cpp
)

# Version header for --version flag
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/version.h)

add_executable(simulator ${SIMULATOR_SOURCES})

target_include_directories(simulator PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include 
    ${CMAKE_CURRENT_SOURCE_DIR}/include/graphs
    ${CMAKE_CURRENT_SOURCE_DIR}/include/routingAlgorithms
    ${CMAKE_CURRENT_SOURCE_DIR}/include/arbiters
    ${CMAKE_CURRENT_SOURCE_DIR}/include/generators
    ${CMAKE_CURRENT_SOURCE_DIR}/include/generators/coreToMc
    ${CMAKE_CURRENT_SOURCE_DIR}/include/generators/allToAll
    ${CMAKE_CURRENT_SOURCE_DIR}/include/protocols
    ${CMAKE_CURRENT_BINARY_DIR})

# Compiler warnings
if(MSVC)
    target_compile_options(simulator PRIVATE /W4)
else()
    target_compile_options(simulator PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Link OpenMP if available
if(OpenMP_CXX_FOUND)
    target_link_libraries(simulator PRIVATE OpenMP::OpenMP_CXX)
endif()

# Install target
install(TARGETS simulator RUNTIME DESTINATION bin)

# Testing support
enable_testing()

option(BUILD_TESTS "Build unit tests" OFF)
if(BUILD_TESTS)
    set(GTEST_AVAILABLE FALSE)
    # Prefer system package (apt install googletest / libgtest-dev) - no GitHub fetch
    find_package(GTest QUIET)
    if(GTest_FOUND)
        set(GTEST_AVAILABLE TRUE)
        message(STATUS "Using system GTest")
    elseif(EXISTS "/usr/src/googletest/CMakeLists.txt")
        # libgtest-dev installs source here; build as part of our project
        add_subdirectory(/usr/src/googletest googletest_build)
        set(GTEST_AVAILABLE TRUE)
        message(STATUS "Using googletest from /usr/src/googletest")
    endif()
    if(NOT GTEST_AVAILABLE)
        # Fallback: fetch from GitHub (requires network)
        include(FetchContent)
        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.14.0
        )
        set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()

    # Build a library from simulator sources (excluding main.cpp) for testing
    set(SIMULATOR_LIB_SOURCES ${SIMULATOR_SOURCES})
    list(REMOVE_ITEM SIMULATOR_LIB_SOURCES src/main.cpp)
    add_library(simulator_lib STATIC ${SIMULATOR_LIB_SOURCES})
    target_include_directories(simulator_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    if(OpenMP_CXX_FOUND)
        target_link_libraries(simulator_lib PUBLIC OpenMP::OpenMP_CXX)
    endif()

    add_subdirectory(tests)
endif()

# Fabric / multi-ring tests (independent of the legacy GTest suite above).
option(BUILD_FABRIC_TESTS "Build fabric and multi-ring tests" ON)
if(BUILD_FABRIC_TESTS)
    set(FABRIC_LIB_SOURCES ${SIMULATOR_SOURCES})
    list(REMOVE_ITEM FABRIC_LIB_SOURCES src/main.cpp)
    add_library(noc_core STATIC ${FABRIC_LIB_SOURCES})
    get_target_property(SIM_INCLUDES simulator INCLUDE_DIRECTORIES)
    target_include_directories(noc_core PUBLIC ${SIM_INCLUDES})
    if(OpenMP_CXX_FOUND)
        target_link_libraries(noc_core PUBLIC OpenMP::OpenMP_CXX)
    endif()
    file(GLOB FABRIC_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/fabric/test_*.cpp)
    add_executable(fabric_tests ${FABRIC_TEST_SOURCES})
    target_link_libraries(fabric_tests PRIVATE noc_core)
    target_compile_definitions(fabric_tests PRIVATE FABRIC_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    if(NOT MSVC)
        target_compile_options(fabric_tests PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME fabric_tests COMMAND fabric_tests)
endif()
