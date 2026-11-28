// Dump one die's route tables in the ESL `{module}_router_<channel>.txt` format.
#include "graphs/ring/MultiRing.h"
#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::cerr << "usage: ring_route_dump <manyring.csv> <dv200|any> <out_prefix> [--allow-shared-ni]\n";
        return 2;
    }
    const bool strictSlots = !(argc == 5 && std::string(argv[4]) == "--allow-shared-ni");
    if (argc == 5 && strictSlots) {
        std::cerr << "unknown option " << argv[4] << "\n";
        return 2;
    }
    const std::string policyName = argv[2];
    ring::TwoHopPolicy policy;
    if (policyName == "dv200") policy = ring::TwoHopPolicy::DV200;
    else if (policyName == "any") policy = ring::TwoHopPolicy::Any;
    else {
        std::cerr << "policy must be dv200 or any\n";
        return 2;
    }
    const auto mr = ring::MultiRing::load(argv[1], policy, strictSlots);
    const char *names[] = {"Req", "Rsp", "Snp", "Dat"};
    const ring::Channel channels[] = {ring::Channel::REQ, ring::Channel::RSP, ring::Channel::SNP,
                                      ring::Channel::DAT};
    for (int c = 0; c < ring::kChannelCount; c++) {
        if (mr->subCnt[c] == 0) continue;
        const std::string path = std::string(argv[3]) + "_router_" + names[c] + ".txt";
        std::ofstream out(path);
        if (!out) {
            std::cerr << "cannot write " << path << "\n";
            return 1;
        }
        mr->dumpRoutes(channels[c], out);
        std::cerr << path << "\n";
    }
    return 0;
}
