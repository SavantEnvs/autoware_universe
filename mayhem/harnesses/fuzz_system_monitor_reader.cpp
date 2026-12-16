// Fuzz the request handling of autoware_system_monitor's root-run reader daemons. Both daemons accept
// one request per connection on a world-accessible UNIX socket and decode it with
// boost::archive::text_iarchive:
//   - traffic_reader: TrafficReaderService::handle_message (reader/traffic_reader/
//     traffic_reader_service.cpp) -> start_nethogs / get_result / skip_nethogs.
//   - hdd_reader: the per-request body of run() (reader/hdd_reader/hdd_reader.cpp, built with
//     -Dmain=hdd_reader_main) -> get_hdd_info / unmount_device_with_lazy.
//
// Input: byte 0 picks the daemon (bit 0: 0 = traffic_reader, 1 = hdd_reader); the rest is exactly
// what the daemon reads off the socket, delivered into the same buffer the daemon uses
// (traffic_reader: char[1024]{} filled by read_some(1024); hdd_reader: char[1024]{} filled by
// recv(1023) and NUL-terminated).
//
// Stubbed side effects (environment only; no autoware code is replaced):
//   - `nethogs` (spawned by execute_nethogs via PATH) is a fake script in a private temp dir
//     prepended to PATH; it prints canned nethogs -t output that names this process and echoes the
//     requested devices, so the output parsing (get_command_line*) runs.
//   - `/usr/bin/umount -l <dev>` (unmount_device_with_lazy) is redirected by an execve() wrapper to a
//     fake that exits 0, so no filesystem is ever unmounted.
//   - SG_IO / NVMe admin ioctl()s (get_hdd_info) fail with EIO instead of reaching a real disk.
//
// State: each input gets a fresh TrafficReaderService and fresh archives; its nethogs thread is
// joined before the input ends. The fake-tool directory is written once at init and only read.
#include "system_monitor/hdd_reader/hdd_reader.hpp"
#include "system_monitor/traffic_reader/traffic_reader_service.hpp"

#include <boost/archive/text_iarchive.hpp>
#include <boost/archive/text_oarchive.hpp>

#include <linux/nvme_ioctl.h>
#include <scsi/sg.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>

// hdd_reader.cpp's request handlers (global functions in the daemon's translation unit).
int get_hdd_info(boost::archive::text_iarchive & ia, boost::archive::text_oarchive & oa);
int unmount_device_with_lazy(boost::archive::text_iarchive & ia, boost::archive::text_oarchive & oa);

namespace
{
std::string g_fake_dir;
std::string g_fake_umount;

void write_script(const std::string & path, const char * body)
{
  FILE * f = fopen(path.c_str(), "w");
  if (!f) abort();
  fputs(body, f);
  fclose(f);
  chmod(path.c_str(), 0755);
}

struct Service : traffic_reader_service::TrafficReaderService
{
  Service() : TrafficReaderService("") {}
  using TrafficReaderService::handle_message;
  using TrafficReaderService::socket_;
  using TrafficReaderService::thread_;
  using TrafficReaderService::io_service_;
};

void fuzz_traffic_reader(const uint8_t * data, size_t size)
{
  // TrafficReaderService::run(): char buffer[1024]{}; socket_->read_some(buffer, sizeof(buffer)).
  // A read of 0 bytes is EOF, an error_code that makes run() skip the connection.
  if (size == 0) return;
  char buffer[1024]{};
  memcpy(buffer, data, size < sizeof(buffer) ? size : sizeof(buffer));

  Service svc;
  // run() hands handle_message a connected socket_ (get_result writes the reply to it).
  boost::asio::local::stream_protocol::socket peer(svc.io_service_);
  svc.socket_ = std::make_unique<boost::asio::local::stream_protocol::socket>(svc.io_service_);
  boost::asio::local::connect_pair(*svc.socket_, peer);

  svc.handle_message(buffer);  // the daemon does not catch here: an escaping exception kills it

  if (svc.thread_.joinable()) svc.thread_.join();  // let the nethogs run finish, as the daemon does
  svc.socket_->close();
  peer.close();
}

void fuzz_hdd_reader(const uint8_t * data, size_t size)
{
  // run(): char buf[1024]{}; recv(new_sock, buf, sizeof(buf) - 1, 0); ret == 0 -> return.
  char buf[1024]{};
  size_t n = size < sizeof(buf) - 1 ? size : sizeof(buf) - 1;
  if (n == 0) return;
  memcpy(buf, data, n);
  buf[sizeof(buf) - 1] = '\0';

  // run() lets archive exceptions escape to main(), which catches std::exception and exits.
  try {
    uint8_t request_id;
    std::istringstream iss(buf);
    boost::archive::text_iarchive ia(iss);
    try {
      ia & request_id;
    } catch (const std::exception &) {
      return;
    }
    std::ostringstream oss;
    boost::archive::text_oarchive oa(oss);
    switch (request_id) {
      case HddReaderRequestId::GetHddInfo:
        get_hdd_info(ia, oa);
        break;
      case HddReaderRequestId::UnmountDevice:
        unmount_device_with_lazy(ia, oa);
        break;
      default:
        break;
    }
  } catch (const std::exception &) {
  }
}
}  // namespace

// Environment stubs (see the header comment).
extern "C" int execve(const char * path, char * const argv[], char * const envp[])
{
  if (path && strcmp(path, "/usr/bin/umount") == 0 && !g_fake_umount.empty()) {
    path = g_fake_umount.c_str();
  }
  return static_cast<int>(syscall(SYS_execve, path, argv, envp));
}

extern "C" int ioctl(int fd, unsigned long request, ...)  // NOLINT(runtime/int)
{
  va_list ap;
  va_start(ap, request);
  void * arg = va_arg(ap, void *);
  va_end(ap);
  if (request == SG_IO || request == NVME_IOCTL_ADMIN_CMD) {
    errno = EIO;
    return -1;
  }
  return static_cast<int>(syscall(SYS_ioctl, fd, request, arg));
}

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
  const char * tmp = getenv("TMPDIR");
  std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/sysmon-fuzz-XXXXXX";
  if (!mkdtemp(tmpl.data())) abort();
  g_fake_dir = tmpl;
  write_script(
    g_fake_dir + "/nethogs",
    "#!/bin/sh\n"
    "echo 'Refreshing:'\n"
    "printf 'usr/bin/fuzz/%s/1000\\t0.5\\t1.0\\n' \"$PPID\"\n"
    "for a in \"$@\"; do printf '%s/%s/0\\t0\\t0\\n' \"$a\" \"$PPID\"; done\n"
    "printf 'unknown TCP/0/0\\t0\\t0\\n'\n");
  g_fake_umount = g_fake_dir + "/umount";
  write_script(g_fake_umount, "#!/bin/sh\nexit 0\n");
  const char * path = getenv("PATH");
  std::string new_path = g_fake_dir + ":" + (path ? path : "/usr/bin:/bin");
  setenv("PATH", new_path.c_str(), 1);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t * data, size_t size)
{
  if (size < 1) return -1;
  if (data[0] & 1) {
    fuzz_hdd_reader(data + 1, size - 1);
  } else {
    fuzz_traffic_reader(data + 1, size - 1);
  }
  return 0;
}
