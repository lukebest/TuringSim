add_executable(simulator_tests
    test_packet.cpp
    test_config_parser.cpp
    test_config_parser_edge.cpp
    test_algorithm_factory.cpp
    test_graph.cpp
    test_routing.cpp
    test_routing_algorithms.cpp
    test_traffic_generator.cpp
    test_simulator_step.cpp
    test_integration.cpp
)

target_link_libraries(simulator_tests PRIVATE
    simulator_lib
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(simulator_tests
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
