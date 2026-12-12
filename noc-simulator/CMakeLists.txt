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

find_package(fmt REQUIRED)

# Explicit source file listing (CMake best practice over GLOB)
set(SIMULATOR_SOURCES
    src/main.cpp
    src/ConfigParser.cpp

    src/protocols/CHIProtocol.cpp
    src/protocols/ReqRepProtocol.cpp
    src/protocols/RequestProtocol.cpp
    src/protocols/TraceProtocol.cpp
    src/protocols/CollectiveProtocol.cpp
    src/protocols/FabricProtocol.cpp
    src/protocols/CoreProtocol.cpp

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
    src/routingAlgorithms/BestEffortXYRouting.cpp

    src/graphs/Graph.cpp
    src/graphs/TileGraph.cpp
    src/graphs/Mesh.cpp
    src/graphs/StripedMesh.cpp

    # Multi-ring topology (graphs/ring): static description + ESL timing wrapper
    src/graphs/ring/PortConfig.cpp
    src/graphs/ring/Ring.cpp
    src/graphs/ring/MultiRing.cpp
    src/graphs/ring/MultiDieTopology.cpp
    src/graphs/ring/Bridge.cpp
    src/graphs/ring/LinkGateway.cpp
    src/graphs/ring/DieEngine.cpp
    src/graphs/ring/MultiRingFabric.cpp
    src/graphs/ring/policies/Mechanisms.cpp
    src/graphs/GraphFabric.cpp

    # 3DIO die-to-die link (depends on fabric/ only)
    src/dio3d/Dio3dConfig.cpp
    src/dio3d/Dio3dPerfCnt.cpp
    src/dio3d/Dio3d.cpp

    # D2D SLLC die-to-die link (depends on fabric/ only)
    src/sllc/SllcConfig.cpp
    src/sllc/SllcLink.cpp

    # Reference node models (depend on fabric/ only)
    src/endpoints/Endpoints.cpp
)

# Composable fabric layer (topology independent). Shared by the simulator and
# by external node models such as the core simulator, so it is the only place
# these symbols are defined.
add_library(noc_fabric STATIC
    src/Utils.cpp
    src/fabric/CalibTrace.cpp
    src/fabric/Kernel.cpp
    src/fabric/Endpoint.cpp
    src/fabric/Fabric.cpp
    src/fabric/FlitTrace.cpp)
target_include_directories(noc_fabric PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
if(NOT MSVC)
    target_compile_options(noc_fabric PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Core model attached to the AIC ports (CoreProtocol). Any directory that
# provides a `coresim` target implementing coresim/api/ can be swapped in.
set(CORESIM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../core-simulator CACHE PATH "core simulator implementing coresim/api")
add_subdirectory(${CORESIM_DIR} ${CMAKE_CURRENT_BINARY_DIR}/coresim)

# Memory-side models (COC today) attached to the TOP gateways (CoreProtocol
# coc=on). Any directory that provides a `memsim` target implementing
# memsim/api/ can be swapped in.
set(MEMSIM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../memory-simulator CACHE PATH "memory simulator implementing memsim/api")
add_subdirectory(${MEMSIM_DIR} ${CMAKE_CURRENT_BINARY_DIR}/memsim)

# Ported SystemC-free ESL CHI ring NoC engine (from bufferless-ring-noc)
set(CHI_RING_ESL_SOURCES
    src/graphs/ring/esl/TBridge.cpp
    src/graphs/ring/esl/TCrossStation.cpp
    src/graphs/ring/esl/TCsConfig.cpp
    src/graphs/ring/esl/TCsHighWay.cpp
    src/graphs/ring/esl/TMultiRing.cpp
    src/graphs/ring/esl/TNetwork.cpp
    src/graphs/ring/esl/TNetworkInterface.cpp
    src/graphs/ring/esl/TNetworkInterfaceBase.cpp
    src/graphs/ring/esl/TNetworkInterfaceRbrg.cpp
    src/graphs/ring/esl/TNetworkInterfaceXbar.cpp
    src/graphs/ring/esl/TPortConfig.cpp
    src/graphs/ring/esl/TReserveState.cpp
    src/graphs/ring/esl/TRing.cpp
    src/graphs/ring/esl/TRingConfig.cpp
    src/graphs/ring/esl/TSchedulerBridge.cpp
)
add_library(chi_ring_fabric STATIC ${CHI_RING_ESL_SOURCES})
target_include_directories(chi_ring_fabric SYSTEM PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include/graphs/ring/esl_compat
    ${CMAKE_CURRENT_SOURCE_DIR}/include/graphs/ring/esl
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/toml11
)
target_include_directories(chi_ring_fabric PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(chi_ring_fabric PUBLIC fmt::fmt)
if(NOT MSVC)
    target_compile_options(chi_ring_fabric PRIVATE
        -include ${CMAKE_CURRENT_SOURCE_DIR}/include/graphs/ring/esl_compat/prelude.h
        -Wno-unused-parameter
        -Wno-sign-compare
        -Wno-reorder
        -Wno-unused-variable
        -Wno-unused-but-set-variable
        -Wno-missing-field-initializers
        -Wno-ignored-qualifiers
        -Wno-return-type
        -Wno-maybe-uninitialized
        -Wno-pedantic
        -Wno-parentheses
        -Wno-switch
        -Wno-type-limits
        -Wno-unused-result
    )
endif()

add_executable(simulator ${SIMULATOR_SOURCES})
target_link_libraries(simulator PRIVATE noc_fabric chi_ring_fabric coresim memsim)

target_include_directories(simulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/graphs
    ${CMAKE_CURRENT_SOURCE_DIR}/include/routingAlgorithms
    ${CMAKE_CURRENT_SOURCE_DIR}/include/arbiters
    ${CMAKE_CURRENT_SOURCE_DIR}/include/generators
    ${CMAKE_CURRENT_SOURCE_DIR}/include/generators/coreToMc
    ${CMAKE_CURRENT_SOURCE_DIR}/include/generators/allToAll
    ${CMAKE_CURRENT_SOURCE_DIR}/include/protocols)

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

# Fabric / multi-ring tests
enable_testing()
option(BUILD_FABRIC_TESTS "Build fabric and multi-ring tests" ON)
if(BUILD_FABRIC_TESTS)
    set(FABRIC_LIB_SOURCES ${SIMULATOR_SOURCES})
    list(REMOVE_ITEM FABRIC_LIB_SOURCES src/main.cpp)
    add_library(noc_core STATIC ${FABRIC_LIB_SOURCES})
    get_target_property(SIM_INCLUDES simulator INCLUDE_DIRECTORIES)
    target_include_directories(noc_core PUBLIC ${SIM_INCLUDES})
    target_link_libraries(noc_core PUBLIC noc_fabric chi_ring_fabric coresim memsim)
    if(OpenMP_CXX_FOUND)
        target_link_libraries(noc_core PUBLIC OpenMP::OpenMP_CXX)
    endif()
    file(GLOB FABRIC_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/fabric/test_*.cpp)
    list(REMOVE_ITEM FABRIC_TEST_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/tests/fabric/test_trace_flit.cpp)
    add_executable(fabric_tests ${FABRIC_TEST_SOURCES})
    target_link_libraries(fabric_tests PRIVATE noc_core)
    target_compile_definitions(fabric_tests PRIVATE FABRIC_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
                                                    CORESIM_DATA_DIR="${CORESIM_DIR}/data"
                                                    MEMSIM_DATA_DIR="${MEMSIM_DIR}/data")
    if(NOT MSVC)
        target_compile_options(fabric_tests PRIVATE -Wall -Wextra)
    endif()
    target_compile_definitions(fabric_tests PRIVATE
        ESL_ROUTE_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fabric/data/esl_routes")
    add_test(NAME fabric_tests COMMAND fabric_tests)

    add_executable(ring_route_dump src/tools/ring_route_dump.cpp)
    target_link_libraries(ring_route_dump PRIVATE noc_core)
    if(NOT MSVC)
        target_compile_options(ring_route_dump PRIVATE -Wall -Wextra)
    endif()
endif()
