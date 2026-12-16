// Minimal stand-in for rclcpp::Clock (see README.md). now() is a fixed epoch: callers in the fuzzed
// code and tests only use differences between stamps they advance themselves.
#ifndef MAYHEM_SHIM_RCLCPP_CLOCK_HPP_
#define MAYHEM_SHIM_RCLCPP_CLOCK_HPP_
#include "rclcpp/time.hpp"

enum rcl_clock_type_t { RCL_ROS_TIME = 1, RCL_SYSTEM_TIME = 2, RCL_STEADY_TIME = 3 };

namespace rclcpp
{
class Clock
{
public:
  explicit Clock(rcl_clock_type_t t = RCL_SYSTEM_TIME) : type_(t) {}
  Time now() const { return Time(1000, 0); }

private:
  rcl_clock_type_t type_;
};
}  // namespace rclcpp
#endif
