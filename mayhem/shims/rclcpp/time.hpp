// Minimal stand-in for rclcpp::Time / rclcpp::Duration (see README.md): nanosecond counters.
#ifndef MAYHEM_SHIM_RCLCPP_TIME_HPP_
#define MAYHEM_SHIM_RCLCPP_TIME_HPP_
#include <cstdint>
#include <stdexcept>  // the real rclcpp headers pull these in transitively
#include <string>

namespace builtin_interfaces::msg
{
struct Time
{
  int32_t sec = 0;
  uint32_t nanosec = 0;
};
}  // namespace builtin_interfaces::msg

namespace rclcpp
{
class Duration
{
public:
  explicit Duration(int64_t ns = 0) : ns_(ns) {}
  static Duration from_seconds(double s) { return Duration(static_cast<int64_t>(s * 1e9)); }
  static Duration from_nanoseconds(int64_t ns) { return Duration(ns); }
  double seconds() const { return static_cast<double>(ns_) * 1e-9; }
  int64_t nanoseconds() const { return ns_; }
  bool operator<(const Duration & o) const { return ns_ < o.ns_; }
  bool operator<=(const Duration & o) const { return ns_ <= o.ns_; }
  bool operator>(const Duration & o) const { return ns_ > o.ns_; }
  bool operator>=(const Duration & o) const { return ns_ >= o.ns_; }

private:
  int64_t ns_;
};

class Time
{
public:
  Time() = default;
  Time(int32_t sec, uint32_t nsec) : ns_(static_cast<int64_t>(sec) * 1000000000LL + nsec) {}
  explicit Time(int64_t ns) : ns_(ns) {}
  Time(const builtin_interfaces::msg::Time & t) : Time(t.sec, t.nanosec) {}  // NOLINT
  operator builtin_interfaces::msg::Time() const  // NOLINT
  {
    builtin_interfaces::msg::Time t;
    t.sec = static_cast<int32_t>(ns_ / 1000000000LL);
    t.nanosec = static_cast<uint32_t>(ns_ % 1000000000LL);
    return t;
  }
  double seconds() const { return static_cast<double>(ns_) * 1e-9; }
  int64_t nanoseconds() const { return ns_; }
  Duration operator-(const Time & o) const { return Duration(ns_ - o.ns_); }
  Time operator+(const Duration & d) const { return Time(ns_ + d.nanoseconds()); }
  Time operator-(const Duration & d) const { return Time(ns_ - d.nanoseconds()); }
  Time & operator+=(const Duration & d)
  {
    ns_ += d.nanoseconds();
    return *this;
  }
  bool operator<(const Time & o) const { return ns_ < o.ns_; }
  bool operator<=(const Time & o) const { return ns_ <= o.ns_; }
  bool operator>(const Time & o) const { return ns_ > o.ns_; }
  bool operator>=(const Time & o) const { return ns_ >= o.ns_; }
  bool operator==(const Time & o) const { return ns_ == o.ns_; }
  bool operator!=(const Time & o) const { return ns_ != o.ns_; }

private:
  int64_t ns_ = 0;
};
}  // namespace rclcpp
#endif
