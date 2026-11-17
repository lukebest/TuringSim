#ifndef FABRIC_STATS_H
#define FABRIC_STATS_H

#include <cstdint>
#include <limits>
#include <map>
#include <ostream>
#include <string>
#include <vector>

namespace fabric {

// Running min/avg/max accumulator.
struct Accum {
    std::int64_t n = 0;
    double sum = 0;
    double min = std::numeric_limits<double>::infinity();
    double max = -std::numeric_limits<double>::infinity();
    void add(double v) {
        n++;
        sum += v;
        if (v < min) min = v;
        if (v > max) max = v;
    }
    double avg() const { return n ? sum / n : 0.0; }
};

// Ordered key/value statistics sink. Keys are written in insertion order so
// output files are stable and diffable.
class Stats {
  public:
    void set(const std::string &key, double v);
    void add(const std::string &key, double v); // accumulate
    void accum(const std::string &prefix, const Accum &a);
    void histogram(const std::string &key, const std::map<std::int64_t, std::int64_t> &h);
    double get(const std::string &key) const;
    bool has(const std::string &key) const { return index_.count(key) > 0; }
    void write(std::ostream &out) const;

  private:
    std::vector<std::pair<std::string, std::string>> rows_;
    std::map<std::string, std::size_t> index_;
    std::map<std::string, double> values_;
    void put(const std::string &key, const std::string &text, double v);
};

} // namespace fabric

#endif
