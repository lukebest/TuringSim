#ifndef PROCESSING_ELEMENT_H
#define PROCESSING_ELEMENT_H

#include "Component.h"

class ProcessingElement : public Node {
  public:
    using Node::Node; // Inherit Node's constructor
    void process() override;
    // PEs are leaves, so they effectively allow "U-turns" (sending back out)
    // But they don't count as "skipping" a U-turn opportunity for routing logic
    bool canPerformUTurn() const override { return true; }
};

class MemoryController : public ProcessingElement {
  public:
    using ProcessingElement::ProcessingElement; // Inherit ProcessingElement's
                                                // constructor
    void process() override;
    std::string getType() const override { return "MemoryController"; }
};

class Core : public ProcessingElement {
  public:
    using ProcessingElement::ProcessingElement; // Inherit ProcessingElement's
                                                // constructor
    void process() override;
    std::string getType() const override { return "Core"; }
};

class UB : public ProcessingElement {
  public:
    using ProcessingElement::ProcessingElement; // Inherit ProcessingElement's
                                                // constructor
    void process() override;
    std::string getType() const override { return "UB"; }
};

class Dummy : public ProcessingElement {
  public:
    using ProcessingElement::ProcessingElement; // Inherit ProcessingElement's
                                                // constructor
    void process() override;
    std::string getType() const override { return "Dummy"; }
};

#endif // PROCESSING_ELEMENT_H
