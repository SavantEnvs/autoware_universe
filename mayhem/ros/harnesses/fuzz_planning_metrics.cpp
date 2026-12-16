// Fuzz autoware_planning_evaluator's MetricsCalculator (evaluator/autoware_planning_evaluator
// src/metrics_calculator.cpp + src/metrics/*.cpp): the planning_evaluator node feeds it the planned,
// reference and previous trajectories and the ego odometry it receives over ROS topics, then evaluates
// every enabled Metric. The harness builds those messages from the fuzz bytes and evaluates every
// Metric, as the node's onTrajectory callback does. Reaches calc_lookahead_trajectory_distance
// (stability metrics; upstream fix 5a64f3e694).
#include "autoware/planning_evaluator/metrics_calculator.hpp"

#include <fuzzer/FuzzedDataProvider.h>

#include <autoware_planning_msgs/msg/trajectory.hpp>
#include <geometry_msgs/msg/pose.hpp>
#include <nav_msgs/msg/odometry.hpp>

#include <cstdint>

namespace
{
using planning_diagnostics::Metric;
using planning_diagnostics::MetricsCalculator;
using autoware_planning_msgs::msg::Trajectory;
using autoware_planning_msgs::msg::TrajectoryPoint;

double coord(FuzzedDataProvider & fdp)
{
  return fdp.ConsumeFloatingPointInRange<double>(-1000.0, 1000.0);
}

geometry_msgs::msg::Pose make_pose(FuzzedDataProvider & fdp)
{
  geometry_msgs::msg::Pose p;
  p.position.x = coord(fdp);
  p.position.y = coord(fdp);
  p.position.z = coord(fdp);
  p.orientation.x = fdp.ConsumeFloatingPointInRange<double>(-1.0, 1.0);
  p.orientation.y = fdp.ConsumeFloatingPointInRange<double>(-1.0, 1.0);
  p.orientation.z = fdp.ConsumeFloatingPointInRange<double>(-1.0, 1.0);
  p.orientation.w = fdp.ConsumeFloatingPointInRange<double>(-1.0, 1.0);
  return p;
}

Trajectory make_trajectory(FuzzedDataProvider & fdp)
{
  Trajectory t;
  const size_t n = fdp.ConsumeIntegralInRange<size_t>(0, 64);
  for (size_t i = 0; i < n && fdp.remaining_bytes() > 0; ++i) {
    TrajectoryPoint pt;
    pt.pose = make_pose(fdp);
    pt.longitudinal_velocity_mps = fdp.ConsumeFloatingPointInRange<float>(-50.0f, 50.0f);
    pt.lateral_velocity_mps = fdp.ConsumeFloatingPointInRange<float>(-50.0f, 50.0f);
    pt.acceleration_mps2 = fdp.ConsumeFloatingPointInRange<float>(-20.0f, 20.0f);
    pt.heading_rate_rps = fdp.ConsumeFloatingPointInRange<float>(-5.0f, 5.0f);
    pt.front_wheel_angle_rad = fdp.ConsumeFloatingPointInRange<float>(-1.0f, 1.0f);
    pt.time_from_start.sec = fdp.ConsumeIntegralInRange<int32_t>(0, 100);
    pt.time_from_start.nanosec = fdp.ConsumeIntegralInRange<uint32_t>(0, 999999999);
    t.points.push_back(pt);
  }
  return t;
}
}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  FuzzedDataProvider fdp(data, size);
  MetricsCalculator calc;
  calc.parameters.trajectory.min_point_dist_m = fdp.ConsumeFloatingPointInRange<double>(0.0, 5.0);
  calc.parameters.trajectory.evaluation_time_s = fdp.ConsumeFloatingPointInRange<double>(0.0, 20.0);
  calc.parameters.trajectory.lookahead.max_dist_m = fdp.ConsumeFloatingPointInRange<double>(0.0, 50.0);
  calc.parameters.trajectory.lookahead.max_time_s = fdp.ConsumeFloatingPointInRange<double>(0.0, 20.0);

  nav_msgs::msg::Odometry odom;
  odom.pose.pose = make_pose(fdp);
  odom.twist.twist.linear.x = fdp.ConsumeFloatingPointInRange<double>(-50.0, 50.0);
  calc.setEgoPose(odom);
  calc.setReferenceTrajectory(make_trajectory(fdp));
  calc.setPreviousTrajectory(make_trajectory(fdp));
  const Trajectory traj = make_trajectory(fdp);
  const auto base = make_pose(fdp);
  const auto target = make_pose(fdp);

  for (int m = 0; m < static_cast<int>(Metric::SIZE); ++m) {
    calc.calculate(static_cast<Metric>(m), traj);
    calc.calculate(static_cast<Metric>(m), base, target);
  }
  return 0;
}
