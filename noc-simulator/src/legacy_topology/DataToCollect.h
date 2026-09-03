#ifndef DATA_TO_COLLECT_H
#define DATA_TO_COLLECT_H

#include <string>

struct DataToCollect {
    bool collectAnimation = false;
    long long animationBeginning = -1;
    long long animationEnd = -1;
    bool trackMostDeflectedPacket = -1;
    bool collectVizFrames = false;
    bool collectVizHeatmap = false;
    bool collectLogging = false;
    std::string outputDir;
};

#endif
