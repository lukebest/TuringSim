#include "Router.h"
#include <iostream>

void Router::process() { std::cout << "Processing in Router" << std::endl; }

void LargeRouter::process() {
    std::cout << "Processing in LargeRouter" << std::endl;
}

void SmallRouter::process() {
    std::cout << "Processing in SmallRouter" << std::endl;
}
