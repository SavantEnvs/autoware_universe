// Fuzz the diagnostic graph configuration of autoware_diagnostic_graph_aggregator: the fuzz input is
// the graph YAML file the aggregator node and the `tree` tool load (graph_file parameter). It goes
// through the public Graph(path) constructor (YAML parsing, substitutions, file includes, edits,
// unit/link resolution, topological sort), then the graph is driven the way the aggregator node does
// it: create_struct_msg, a few DiagnosticArray updates, create_status_msg / create_unknown_msg.
//
// Input layout: the first byte is a level-stream length n (0..15); the next n bytes are diagnostic
// levels fed to the graph's leaves step by step; the rest is the YAML file.
#include "graph/graph.hpp"
#include "graph/diags.hpp"
#include "types/diagnostics.hpp"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

using namespace autoware::diagnostic_graph_aggregator;  // NOLINT(build/namespaces)

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  if (size < 1) return 0;
  size_t n = data[0] & 0x0f;
  if (n > size - 1) n = size - 1;
  const uint8_t * levels = data + 1;
  const uint8_t * yaml = data + 1 + n;
  const size_t yaml_size = size - 1 - n;

  const char * tmpdir = std::getenv("TMPDIR");
  std::string path = std::string(tmpdir && *tmpdir ? tmpdir : "/tmp") + "/fuzz_graph_XXXXXX.yaml";
  const int fd = mkstemps(path.data(), 5);
  if (fd < 0) return 0;
  FILE * f = fdopen(fd, "wb");
  if (!f) {
    close(fd);
    unlink(path.c_str());
    return 0;
  }
  fwrite(yaml, 1, yaml_size, f);
  fclose(f);

  try {
    Graph graph(path);
    rclcpp::Time stamp(1000, 0);
    graph.create_struct_msg(stamp);
    graph.reset();
    for (size_t step = 0; step <= n; ++step) {
      DiagnosticArray array;
      array.header.stamp = stamp;
      size_t i = 0;
      for (const auto * diag : graph.diags()) {
        DiagnosticStatus status;
        status.name = diag->name();
        status.level = step < n ? static_cast<uint8_t>((levels[step] >> (2 * (i++ % 4))) & 3) : 3;
        array.status.push_back(status);
      }
      DiagnosticStatus unknown;
      unknown.name = "/mayhem/unknown";
      unknown.level = DiagnosticStatus::WARN;
      array.status.push_back(unknown);
      graph.update(stamp, array);
      graph.update(stamp);
      graph.create_status_msg(stamp);
      if (step == 1) graph.set_initializing(false);
      stamp += rclcpp::Duration::from_seconds(0.5);
    }
    graph.create_unknown_msg(stamp);
  } catch (const std::exception &) {
    // Invalid configurations are reported by exceptions (ConfigError, YAML::Exception).
  }
  unlink(path.c_str());
  return 0;
}
