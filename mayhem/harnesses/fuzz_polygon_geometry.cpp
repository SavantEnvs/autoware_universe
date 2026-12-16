// Fuzz the 2D polygon algorithms of autoware_universe_utils that planners and perception run on
// object footprints, lanelet areas and detection polygons: ear-clipping triangulation (with holes,
// both the alt:: and Boost.Geometry entry points), convex hull, simplify, GJK and SAT collision
// checks and the alt:: predicates (area, intersects, within, distance, touches, envelope).
//
// Input layout: ring count / point counts and coordinates are decoded with FuzzedDataProvider.
// Coordinates are finite doubles in [-1e4, 1e4] m: footprints come from finite sensor/map values.
#include "autoware/universe_utils/geometry/alt_geometry.hpp"
#include "autoware/universe_utils/geometry/ear_clipping.hpp"
#include "autoware/universe_utils/geometry/gjk_2d.hpp"
#include "autoware/universe_utils/geometry/sat_2d.hpp"

#include <fuzzer/FuzzedDataProvider.h>

#include <vector>

namespace au = autoware::universe_utils;

static au::alt::PointList2d ring(FuzzedDataProvider & fdp, size_t max_points)
{
  au::alt::PointList2d pts;
  const size_t n = fdp.ConsumeIntegralInRange<size_t>(0, max_points);
  for (size_t i = 0; i < n && fdp.remaining_bytes() > 0; ++i) {
    const double x = fdp.ConsumeFloatingPointInRange<double>(-1e4, 1e4);
    const double y = fdp.ConsumeFloatingPointInRange<double>(-1e4, 1e4);
    pts.emplace_back(x, y);
  }
  return pts;
}

static au::Polygon2d to_boost(const au::alt::PointList2d & outer, const std::vector<au::alt::PointList2d> & inners)
{
  au::Polygon2d poly;
  for (const auto & p : outer) poly.outer().emplace_back(p.x(), p.y());
  for (const auto & r : inners) {
    poly.inners().emplace_back();
    for (const auto & p : r) poly.inners().back().emplace_back(p.x(), p.y());
  }
  return poly;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  FuzzedDataProvider fdp(data, size);
  const auto outer = ring(fdp, 48);
  std::vector<au::alt::PointList2d> inners(fdp.ConsumeIntegralInRange<size_t>(0, 3));
  for (auto & r : inners) r = ring(fdp, 16);
  const auto other = ring(fdp, 16);
  const double tol = fdp.ConsumeFloatingPointInRange<double>(0.0, 100.0);

  // Triangulation: the Boost.Geometry entry point and the alt:: one.
  // The Boost entry point converts with alt::Polygon2d::create(polygon).value() (ear_clipping.cpp,
  // triangulate(const Polygon2d &)), so its contract is a polygon create() accepts.
  const auto boost_poly = to_boost(outer, inners);
  if (au::alt::Polygon2d::create(boost_poly)) au::triangulate(boost_poly);
  if (auto poly = au::alt::Polygon2d::create(outer, inners)) {
    au::correct(*poly);
    au::is_convex(*poly);
    au::envelope(*poly);
    au::triangulate(*poly);
  }

  au::simplify(outer, tol);
  au::is_clockwise(outer);

  // Convex predicates take convex polygons by contract; feed them the convex hulls.
  const au::alt::Points2d pts1(outer.begin(), outer.end());
  const au::alt::Points2d pts2(other.begin(), other.end());
  const auto hull1 = au::convex_hull(pts1);
  const auto hull2 = au::convex_hull(pts2);
  if (hull1) {
    au::area(*hull1);
    for (const auto & p : pts2) {
      au::within(p, *hull1);
      au::covered_by(p, *hull1);
      au::touches(p, *hull1);
      au::distance(p, *hull1);
    }
  }
  if (hull1 && hull2) {
    au::intersects(*hull1, *hull2);
    au::disjoint(*hull1, *hull2);
    au::within(*hull1, *hull2);
    au::equals(*hull1, *hull2);
    const auto b1 = to_boost(hull1->vertices(), {});
    const auto b2 = to_boost(hull2->vertices(), {});
    au::gjk::intersects(b1, b2);
    au::sat::intersects(b1, b2);
  }
  return 0;
}
