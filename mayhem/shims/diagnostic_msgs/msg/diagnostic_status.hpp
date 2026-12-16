// Stand-in for the rosidl-generated diagnostic_msgs/msg/DiagnosticStatus (see ../../README.md),
// field-for-field from DiagnosticStatus.msg / KeyValue.msg.
#ifndef MAYHEM_SHIM_DIAGNOSTIC_STATUS_HPP_
#define MAYHEM_SHIM_DIAGNOSTIC_STATUS_HPP_
#include <cstdint>
#include <string>
#include <vector>

namespace diagnostic_msgs::msg
{
struct KeyValue
{
  std::string key;
  std::string value;
};
struct DiagnosticStatus
{
  using _level_type = uint8_t;
  static constexpr uint8_t OK = 0;
  static constexpr uint8_t WARN = 1;
  static constexpr uint8_t ERROR = 2;
  static constexpr uint8_t STALE = 3;
  uint8_t level = 0;
  std::string name;
  std::string message;
  std::string hardware_id;
  std::vector<KeyValue> values;
};
}  // namespace diagnostic_msgs::msg
#endif
