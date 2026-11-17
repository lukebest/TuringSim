#ifndef FABRIC_TEST_MAIN_H
#define FABRIC_TEST_MAIN_H

// Tiny dependency-free test harness for the fabric / ring tests.
#include <cstdlib>
#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace ft {

struct Case {
    std::string name;
    std::function<void()> fn;
};
inline std::vector<Case> &registry() {
    static std::vector<Case> r;
    return r;
}
struct Reg {
    Reg(const char *n, std::function<void()> f) { registry().push_back({n, std::move(f)}); }
};
struct Failure : std::exception {
    std::string msg;
    explicit Failure(std::string m) : msg(std::move(m)) {}
    const char *what() const noexcept override { return msg.c_str(); }
};

inline int runAll(int argc, char **argv) {
    std::string filter = argc > 1 ? argv[1] : "";
    int failed = 0, ran = 0;
    for (auto &c : registry()) {
        if (!filter.empty() && c.name.find(filter) == std::string::npos) continue;
        ran++;
        try {
            c.fn();
            std::cout << "[ OK ] " << c.name << std::endl;
        } catch (const std::exception &e) {
            failed++;
            std::cout << "[FAIL] " << c.name << ": " << e.what() << std::endl;
        }
    }
    std::cout << ran - failed << "/" << ran << " passed" << std::endl;
    return failed ? 1 : 0;
}

} // namespace ft

#define FT_CAT2(a, b) a##b
#define FT_CAT(a, b) FT_CAT2(a, b)
#define TEST(name)                                                                                 \
    static void FT_CAT(test_, name)();                                                             \
    static ft::Reg FT_CAT(reg_, name)(#name, FT_CAT(test_, name));                                 \
    static void FT_CAT(test_, name)()

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::ostringstream os_;                                                                \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed";                      \
            throw ft::Failure(os_.str());                                                          \
        }                                                                                          \
    } while (0)

#define CHECK_EQ(a, b)                                                                             \
    do {                                                                                           \
        auto va_ = (a);                                                                            \
        auto vb_ = (b);                                                                            \
        if (!(va_ == vb_)) {                                                                       \
            std::ostringstream os_;                                                                \
            os_ << __FILE__ << ":" << __LINE__ << ": CHECK_EQ(" #a ", " #b ") failed: " << va_     \
                << " vs " << vb_;                                                                  \
            throw ft::Failure(os_.str());                                                          \
        }                                                                                          \
    } while (0)

#define CHECK_THROWS(stmt)                                                                         \
    do {                                                                                           \
        bool threw_ = false;                                                                       \
        try {                                                                                      \
            stmt;                                                                                  \
        } catch (const std::exception &) {                                                         \
            threw_ = true;                                                                         \
        }                                                                                          \
        if (!threw_) throw ft::Failure(std::string(__FILE__) + ": expected exception: " #stmt);    \
    } while (0)

#endif
