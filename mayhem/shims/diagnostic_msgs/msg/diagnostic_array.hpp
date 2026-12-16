// Stand-in for the rosidl-generated diagnostic_msgs/msg/DiagnosticArray (see ../../README.md).
#ifndef MAYHEM_SHIM_DIAGNOSTIC_ARRAY_HPP_
#define MAYHEM_SHIM_DIAGNOSTIC_ARRAY_HPP_
#include "diagnostic_msgs/msg/diagnostic_status.hpp"
#include "rclcpp/time.hpp"

#include <string>
#include <vector>

namespace std_msgs::msg
{
struct Header
{
  builtin_interfaces::msg::Time stamp;
  std::string frame_id;
};
}  // namespace std_msgs::msg
namespace diagnostic_msgs::msg
{
struct DiagnosticArray
{
  std_msgs::msg::Header header;
  std::vector<DiagnosticStatus> status;
};
}  // namespace diagnostic_msgs::msg
#endif
