#include "graphs/ring/policies/Mechanisms.h"
#include "Utils.h"
#include <sstream>
#include <stdexcept>

namespace ring {

void Mechanisms::apply(const std::string &spec) {
    std::stringstream ss(spec);
    std::string item;
    while (std::getline(ss, item, ',')) {
        item = utils::trim(item);
        if (item.empty()) continue;
        if (item == "none") { *this = none(); continue; }
        if (item == "all") { *this = Mechanisms(); continue; }
        bool on = true;
        if (item[0] == '-') {
            on = false;
            item = item.substr(1);
        }
        if (item == "itag") itag = on;
        else if (item == "etag") etag = on;
        else if (item == "l1Swap") l1Swap = on;
        else if (item == "l2Swap") l2Swap = on;
        else if (item == "cbusy") cbusy = on;
        else if (item == "leafTag") leafTag = on;
        else if (item == "niFlowCtrl" || item == "flowCtrl") niFlowCtrl = on;
        else if (item == "uturn") uturn = on;
        else if (item == "detour") detour = on;
        else throw std::runtime_error("unknown ring mechanism '" + item + "'");
    }
}

std::string Mechanisms::str() const {
    std::string s;
    auto add = [&](bool v, const char *n) {
        if (v) s += (s.empty() ? "" : ",") + std::string(n);
    };
    add(itag, "itag");
    add(etag, "etag");
    add(l1Swap, "l1Swap");
    add(l2Swap, "l2Swap");
    add(cbusy, "cbusy");
    add(leafTag, "leafTag");
    add(niFlowCtrl, "niFlowCtrl");
    add(uturn, "uturn");
    add(detour, "detour");
    return s.empty() ? "none" : s;
}

} // namespace ring
