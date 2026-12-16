// Stand-in for the rosidl-generated tier4_system_msgs DiagGraphStatus and its element messages
// (see ../../README.md), field-for-field from tier4_autoware_msgs 1.0.0-alpha.
#ifndef MAYHEM_SHIM_DIAG_GRAPH_STATUS_HPP_
#define MAYHEM_SHIM_DIAG_GRAPH_STATUS_HPP_
#include "diagnostic_msgs/msg/diagnostic_status.hpp"
#include "rclcpp/time.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace tier4_system_msgs::msg
{
struct DiagNodeStatus
{
  uint8_t level = 0;
  uint8_t input_level = 0;
  uint8_t latch_level = 0;
  bool is_dependent = false;
  bool is_overridden = false;
};
struct DiagLeafStatus
{
  uint8_t level = 0;
  uint8_t input_level = 0;
  std::string message;
  std::string hardware_id;
  std::vector<diagnostic_msgs::msg::KeyValue> values;
};
struct DiagLinkStatus
{
  uint8_t structure_needs_at_least_one_member = 0;  // empty .msg, as rosidl generates it
};
struct DiagGraphStatus
{
  builtin_interfaces::msg::Time stamp;
  std::string id;
  std::vector<DiagNodeStatus> nodes;
  std::vector<DiagLeafStatus> diags;
  std::vector<DiagLinkStatus> links;
};
}  // namespace tier4_system_msgs::msg
#endif
