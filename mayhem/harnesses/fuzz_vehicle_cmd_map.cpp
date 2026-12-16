// Fuzz the accel/brake/steer calibration map loaders of autoware_raw_vehicle_cmd_converter: the
// fuzz input is the CSV map file (what the node reads from its csv_path_*_map parameters), loaded
// through the public AccelMap/BrakeMap/SteerMap API, then queried like the converter node does.
//
// Input layout: the last 25 bytes (if present) select the map kind, validation and three query
// doubles (FuzzedDataProvider consumes integers from the end); the rest is the CSV file.
#include "autoware_raw_vehicle_cmd_converter/accel_map.hpp"
#include "autoware_raw_vehicle_cmd_converter/brake_map.hpp"
#include "autoware_raw_vehicle_cmd_converter/steer_map.hpp"

#include <fuzzer/FuzzedDataProvider.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using autoware::raw_vehicle_cmd_converter::AccelMap;
using autoware::raw_vehicle_cmd_converter::BrakeMap;
using autoware::raw_vehicle_cmd_converter::SteerMap;

static double query(FuzzedDataProvider & fdp)
{
  // Finite values in a range that covers real maps (m/s, m/s^2, pedal ratio, rad, V).
  return fdp.ConsumeFloatingPointInRange<double>(-100.0, 100.0);
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  FuzzedDataProvider fdp(data, size);
  const uint8_t kind = fdp.ConsumeIntegralInRange<uint8_t>(0, 2);
  const bool validation = fdp.ConsumeBool();
  const double a = query(fdp), b = query(fdp), c = query(fdp);
  const std::string csv = fdp.ConsumeRemainingBytesAsString();

  const char * tmpdir = std::getenv("TMPDIR");
  std::string path = std::string(tmpdir && *tmpdir ? tmpdir : "/tmp") + "/fuzz_map_XXXXXX";
  const int fd = mkstemp(path.data());
  if (fd < 0) return 0;
  FILE * f = fdopen(fd, "wb");
  if (!f) {
    close(fd);
    unlink(path.c_str());
    return 0;
  }
  fwrite(csv.data(), 1, csv.size(), f);
  fclose(f);

  double out = 0.0;
  if (kind == 0) {
    AccelMap m;
    if (m.readAccelMapFromCSV(path, validation)) {
      m.getThrottle(a, b, out);
      m.getAcceleration(c, b, out);
    }
  } else if (kind == 1) {
    BrakeMap m;
    if (m.readBrakeMapFromCSV(path, validation)) {
      m.getBrake(a, b, out);
      m.getAcceleration(c, b, out);
    }
  } else {
    SteerMap m;
    if (m.readSteerMapFromCSV(path, validation)) {
      m.getSteer(a, b, out);
    }
  }
  unlink(path.c_str());
  return 0;
}
