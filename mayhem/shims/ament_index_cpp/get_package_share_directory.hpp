// Stand-in for ament_index_cpp (see README.md): a package's share directory is its directory in this
// source tree ($AUTOWARE_SRC, default /mayhem). Unknown packages throw, like the real lookup.
#ifndef MAYHEM_SHIM_AMENT_INDEX_HPP_
#define MAYHEM_SHIM_AMENT_INDEX_HPP_
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace ament_index_cpp
{
class PackageNotFoundError : public std::out_of_range
{
public:
  explicit PackageNotFoundError(const std::string & name)
  : std::out_of_range("package '" + name + "' not found")
  {
  }
};
inline std::string get_package_share_directory(const std::string & name)
{
  const char * root = std::getenv("AUTOWARE_SRC");
  const std::string base = root ? root : "/mayhem";
  if (name == "autoware_raw_vehicle_cmd_converter") return base + "/vehicle/" + name;
  if (name == "autoware_diagnostic_graph_aggregator") return base + "/system/" + name;
  throw PackageNotFoundError(name);
}
}  // namespace ament_index_cpp
#endif
