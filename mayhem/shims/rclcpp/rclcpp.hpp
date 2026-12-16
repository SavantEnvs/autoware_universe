// Minimal stand-in for the rclcpp logging/clock API used by the fuzzed autoware code (see README.md).
#ifndef MAYHEM_SHIM_RCLCPP_HPP_
#define MAYHEM_SHIM_RCLCPP_HPP_
#include <string>
#include "rclcpp/clock.hpp"
#include "rclcpp/time.hpp"

namespace rclcpp
{
class Logger
{
public:
  explicit Logger(std::string name = "") : name_(std::move(name)) {}
  Logger get_child(const std::string & s) const { return Logger(name_ + "." + s); }
  const char * get_name() const { return name_.c_str(); }

private:
  std::string name_;
};
inline Logger get_logger(const std::string & name) { return Logger(name); }
}  // namespace rclcpp

// Log output is irrelevant to the fuzzed logic; arguments are still evaluated for side effects.
#define MAYHEM_SHIM_LOG(...) do { (void)sizeof(__VA_ARGS__); } while (0)
#define RCLCPP_DEBUG(logger, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_INFO(logger, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_WARN(logger, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_ERROR(logger, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_FATAL(logger, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_WARN_THROTTLE(logger, clock, ms, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_ERROR_THROTTLE(logger, clock, ms, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_INFO_THROTTLE(logger, clock, ms, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_WARN_SKIPFIRST_THROTTLE(logger, clock, ms, ...) MAYHEM_SHIM_LOG(logger)
#define RCLCPP_ERROR_SKIPFIRST_THROTTLE(logger, clock, ms, ...) MAYHEM_SHIM_LOG(logger)
#endif
