// SPDX-License-Identifier: Apache-2.0
// g++ -std=c++17 -pthread -fno-access-control -Iinclude test/restart.cpp src/can_bus.cpp -o /tmp/test_restart && /tmp/test_restart
#include "robstride_sdk/can_bus.hpp"
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstdlib>

using namespace robstride_sdk;
using namespace std::chrono_literals;

int main()
{
  // Use real Linux datagrams and epoll with no CAN interface.
  RobstrideMotor motor(2, 0xfd, ActuatorType::RS00);
  CanBus bus("unused");
  int pair[2];
  if (socketpair(AF_UNIX, SOCK_DGRAM, 0, pair) != 0) {return EXIT_FAILURE;}
  bus.fd_ = pair[0];
  bus.epoll_fd_ = epoll_create1(0);
  epoll_event ev{};
  ev.events = EPOLLIN;
  ev.data.fd = pair[0];
  if (epoll_ctl(bus.epoll_fd_, EPOLL_CTL_ADD, pair[0], &ev) != 0) {return EXIT_FAILURE;}
  bus.RegisterMotor(&motor);

  can_frame frame{};
  frame.can_id = CAN_EFF_FLAG | 0x028002fd;
  frame.can_dlc = 8;
  auto enqueue = [&](uint8_t temp) {
      frame.data[7] = temp;
      return send(pair[1], &frame, sizeof(frame), 0) == sizeof(frame);
    };
  auto wait_for_reply = [&](uint64_t previous = 0) {
      for (int i = 0; i < 250 && motor.state().last_update_ns == previous; ++i) {
        std::this_thread::sleep_for(1ms);
      }
      return motor.state().last_update_ns != previous;
    };

  // Accumulate a nonzero wrap offset before stopping. The freshness reset
  // must not erase the separate clock used to expire that offset.
  frame.data[0] = 0xfe;
  bus.Start();
  if (!enqueue(90) || !wait_for_reply()) {return EXIT_FAILURE;}
  if (motor.state().position < 12.0f) {return EXIT_FAILURE;}
  const auto first_stamp = motor.state().last_update_ns.load();
  frame.data[0] = 0x02;
  if (!enqueue(100) || !wait_for_reply(first_stamp)) {return EXIT_FAILURE;}
  bus.Stop();
  if (motor.state().position < 12.5f) {return EXIT_FAILURE;}
  std::this_thread::sleep_for(1100ms);
  if (motor.state().temperature != 10.0f) {return EXIT_FAILURE;}
  if (!enqueue(200)) {return EXIT_FAILURE;}
  bus.Start();
  std::this_thread::sleep_for(20ms);
  if (motor.state().last_update_ns != 0) {return EXIT_FAILURE;}
  if (!enqueue(250) || !wait_for_reply()) {return EXIT_FAILURE;}
  bus.Stop();
  close(pair[1]);
  if (motor.state().position > -12.0f) {return EXIT_FAILURE;}
  if (motor.state().temperature != 25.0f) {return EXIT_FAILURE;}
}
