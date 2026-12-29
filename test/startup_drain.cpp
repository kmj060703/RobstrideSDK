// SPDX-License-Identifier: Apache-2.0
// g++ -std=c++17 -pthread -fno-access-control -Iinclude test/startup_drain.cpp src/can_bus.cpp -Wl,--wrap=recv,--wrap=recvmmsg -o /tmp/test_drain && timeout 10 /tmp/test_drain
// No CAN interface required. Linker wrappers control only the receive calls.
#include "robstride_sdk/can_bus.hpp"
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <system_error>

using namespace robstride_sdk;
using namespace std::chrono_literals;

namespace
{
enum class Mode {plain, flood, interrupt, late_empty, error, pause_drain, pause_batch};
Mode mode = Mode::plain;
std::atomic<bool> entered{false};
std::atomic<bool> resume{false};
int calls = 0;
int batches = 0;

void check(bool ok)
{
  if (!ok) {std::abort();}
}

void pause_call()
{
  entered = true;
  while (!resume) {std::this_thread::yield();}
}

int start_error(CanBus & bus)
{
  try {
    bus.Start();
    return 0;
  } catch (const std::system_error & e) {
    return e.code().value();
  }
}

struct Fixture
{
  RobstrideMotor motor{2, 0xfd, ActuatorType::RS00};
  CanBus bus{"unused"};
  int pair[2];

  Fixture()
  {
    check(socketpair(AF_UNIX, SOCK_DGRAM, 0, pair) == 0);
    bus.fd_ = pair[0];
    bus.epoll_fd_ = epoll_create1(0);
    epoll_event ev{};
    ev.events = EPOLLIN;
    ev.data.fd = pair[0];
    check(epoll_ctl(bus.epoll_fd_, EPOLL_CTL_ADD, pair[0], &ev) == 0);
    bus.RegisterMotor(&motor);
    entered = false;
    resume = false;
    calls = 0;
    batches = 0;
  }

  ~Fixture()
  {
    bus.Close();
    close(pair[1]);
  }

  void check_stopped()
  {
    check(!bus.running_ && !bus.read_thread_.joinable());
  }
};
}  // namespace

extern "C" ssize_t __real_recv(int, void *, size_t, int);
extern "C" ssize_t __wrap_recv(int fd, void * buf, size_t size, int flags)
{
  check((flags & MSG_DONTWAIT) != 0);
  ++calls;
  switch (mode) {
    case Mode::flood: return sizeof(can_frame);
    case Mode::interrupt: errno = EINTR; return -1;
    case Mode::error: errno = EIO; return -1;
    case Mode::late_empty: std::this_thread::sleep_for(20ms); errno = EAGAIN; return -1;
    case Mode::pause_drain: pause_call(); return sizeof(can_frame);
    default: return __real_recv(fd, buf, size, flags);
  }
}

extern "C" int __real_recvmmsg(int, mmsghdr *, unsigned, int, timespec *);
extern "C" int __wrap_recvmmsg(int fd, mmsghdr * msgs, unsigned count, int flags, timespec * ts)
{
  if (mode == Mode::pause_batch) {
    ++batches;
    pause_call();
    return static_cast<int>(count);  // Receive buffers were value-initialized.
  }
  return __real_recvmmsg(fd, msgs, count, flags, ts);
}

int main()
{
  for (Mode scenario : {Mode::flood, Mode::interrupt, Mode::late_empty, Mode::error}) {
    Fixture f;
    mode = scenario;
    f.motor.state().last_update_ns = 42;
    check(start_error(f.bus) == (mode == Mode::error ? EIO : ETIMEDOUT));
    check(calls > 0 && calls <= 4096);
    check(f.motor.state().last_update_ns == 0);
    f.check_stopped();
    mode = Mode::plain;
    f.bus.Start();
    check(f.bus.running_ && f.bus.read_thread_.joinable());
    f.bus.Start();
    f.bus.Stop();
    f.bus.Stop();
    f.check_stopped();
  }

  for (bool close_bus : {false, true}) {
    Fixture f;
    mode = Mode::pause_drain;
    int error = 0;
    std::thread start([&] {error = start_error(f.bus);});
    while (!entered) {std::this_thread::yield();}
    std::thread stop([&] {if (close_bus) {f.bus.Close();} else {f.bus.Stop();}});
    while (f.bus.running_) {std::this_thread::yield();}
    resume = true;
    start.join();
    stop.join();
    check(error == ECANCELED && calls == 1);
    f.check_stopped();
    if (close_bus) {
      check(f.bus.fd_ == -1 && f.bus.epoll_fd_ == -1);
    } else {
      mode = Mode::plain;
      f.bus.Start();
      f.bus.Stop();
      f.check_stopped();
    }
  }

  // Close must join even when every receive would return a full batch.
  Fixture f;
  mode = Mode::pause_batch;
  f.bus.Start();
  can_frame frame{};
  check(send(f.pair[1], &frame, sizeof(frame), 0) == sizeof(frame));
  while (!entered) {std::this_thread::yield();}
  std::thread closing([&] {f.bus.Close();});
  while (f.bus.running_) {std::this_thread::yield();}
  resume = true;
  closing.join();
  check(batches == 1 && f.bus.fd_ == -1 && f.bus.epoll_fd_ == -1);
  f.check_stopped();
}
