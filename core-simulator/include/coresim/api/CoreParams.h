#ifndef CORESIM_API_CORE_PARAMS_H
#define CORESIM_API_CORE_PARAMS_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace coresim {

// Untyped key=value core parameters. The file format is one or more
// `key=value` tokens per line, `#` starts a comment. Each core model
// validates and interprets the keys it knows (unknown keys are an error
// there, not here).
class CoreParams {
  public:
    static CoreParams load(const std::string &path);
    static CoreParams parse(const std::string &text, const std::string &who = "core params");

    void set(const std::string &key, const std::string &value) { kv_[key] = value; }
    bool has(const std::string &key) const { return kv_.count(key) > 0; }
    double num(const std::string &key, double def) const;
    std::string str(const std::string &key, const std::string &def) const;
    // Comma separated list of numbers.
    std::vector<double> list(const std::string &key, const std::vector<double> &def) const;
    const std::map<std::string, std::string> &values() const { return kv_; }

  private:
    std::map<std::string, std::string> kv_;
};

// Parses decimal or 0x-prefixed hexadecimal; throws std::runtime_error.
std::uint64_t parseUint(const std::string &text, const std::string &what);

} // namespace coresim

#endif
