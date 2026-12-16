// Stand-in for the rosidl-generated tier4_system_msgs DiagGraphStruct and its element messages
// (see ../../README.md), field-for-field from tier4_autoware_msgs 1.0.0-alpha.
#ifndef MAYHEM_SHIM_DIAG_GRAPH_STRUCT_HPP_
#define MAYHEM_SHIM_DIAG_GRAPH_STRUCT_HPP_
#include "rclcpp/time.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace tier4_system_msgs::msg
{
struct DiagNodeStruct
{
  std::string path;
  std::string type;
};
struct DiagLeafStruct
{
  uint32_t parent = 0;
  std::string name;
};
struct DiagLinkStruct
{
  uint32_t parent = 0;
  uint32_t child = 0;
};
struct DiagGraphStruct
{
  builtin_interfaces::msg::Time stamp;
  std::string id;
  std::vector<DiagNodeStruct> nodes;
  std::vector<DiagLeafStruct> diags;
  std::vector<DiagLinkStruct> links;
};
}  // namespace tier4_system_msgs::msg
#endif
