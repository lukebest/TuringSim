#ifndef MEMSIM_API_MEM_PARAMS_H
#define MEMSIM_API_MEM_PARAMS_H

#include <map>
#include <string>

namespace memsim {

// Untyped key=value parameters of a memory-side model. The file format is one
// or more `key=value` tokens per line, `#` starts a comment. Each model
// validates and interprets the keys it knows (unknown keys are an error
// there, not here).
class MemParams {
  public:
    static MemParams load(const std::string &path);
    static MemParams parse(const std::string &text, const std::string &who = "mem params");

    void set(const std::string &key, const std::string &value) { kv_[key] = value; }
    bool has(const std::string &key) const { return kv_.count(key) > 0; }
    double num(const std::string &key, double def) const;
    // 0/1/true/false.
    bool flag(const std::string &key, bool def) const;
    std::string str(const std::string &key, const std::string &def) const;
    const std::map<std::string, std::string> &values() const { return kv_; }
    const std::string &originDir() const { return originDir_; }
    void setOriginDir(std::string dir) { originDir_ = std::move(dir); }

  private:
    std::map<std::string, std::string> kv_;
    std::string originDir_;
};

} // namespace memsim

#endif
