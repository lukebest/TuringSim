#ifndef FABRIC_TEST_PATHS_H
#define FABRIC_TEST_PATHS_H

#include <string>

namespace ft {
// Absolute path of noc-simulator/data, injected by CMake.
inline std::string dataDir() { return FABRIC_TEST_DATA_DIR; }
} // namespace ft

#endif
