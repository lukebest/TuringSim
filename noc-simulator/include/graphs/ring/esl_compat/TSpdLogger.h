#pragma once
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

namespace SPD_LOGGER {
struct NullLogger {
    template <typename... Args>
    void info(Args&&...) {}
    template <typename... Args>
    void error(Args&&...) {}
};
using p_logger_t = std::shared_ptr<NullLogger>;

class esl_log {
  public:
    static p_logger_t create_logger(const std::string&, const std::string&) {
        static p_logger_t instance = std::make_shared<NullLogger>();
        return instance;
    }
    static double get_interval(const std::string&) { return interval(); }
    static void set_interval(double value) {
        if (!(value > 0) || !std::isfinite(value))
            throw std::invalid_argument("positive finite log interval required");
        interval() = value;
    }

  private:
    static double& interval() {
        static double value = 1000000.0;
        return value;
    }
};
} // namespace SPD_LOGGER

#define ESL_LOG_TRACEI(...) ((void)0)
#define ESL_LOG_DEBUGI(...) ((void)0)
#define ESL_LOG_INFOI(...) ((void)0)
#define ESL_LOG_INFO(...) ((void)0)
#define ESL_LOG_ERRORI(...) ((void)0)
