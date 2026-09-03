#include "ProcessingElement.h"
#include <iostream>

void ProcessingElement::process() {
    std::cout << "Processing in ProcessingElement" << std::endl;
}

void MemoryController::process() {
    std::cout << "Processing in MemoryController" << std::endl;
}

void Core::process() { std::cout << "Processing in Core" << std::endl; }

void UB::process() { std::cout << "Processing in UB" << std::endl; }
void Dummy::process() { std::cout << "Processing in Dummy" << std::endl; }
