# Header shims for the ROS 2 runtime

The fuzzed code (CSV map loaders of `autoware_raw_vehicle_cmd_converter`, the YAML config loader and
graph of `autoware_diagnostic_graph_aggregator`, the 2D polygon algorithms of
`autoware_universe_utils`) is plain C++ that only touches ROS 2 for logging,
time stamps, message structs and the package-share lookup. ROS 2 (rclcpp, rcl, rosidl, ament) has no
Debian packages and cannot be built inside the org base image in a reasonable time, so these headers
stand in for exactly the ROS API surface those translation units use — nothing here replaces
autoware code. Logging macros discard their output; `rclcpp::Time` keeps nanoseconds like the real
class; `ament_index_cpp::get_package_share_directory` resolves a package to its directory in this
source tree (the package share dir contains the same `data/`, `config/` and `test/` files).
