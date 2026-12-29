// SPDX-License-Identifier: Apache-2.0
// g++ -std=c++17 -pthread -fno-access-control -Iinclude test/frame_filter.cpp src/can_bus.cpp -o /tmp/test_filter && /tmp/test_filter
#include "robstride_sdk/can_bus.hpp"
#include <cstdlib>

using namespace robstride_sdk;

int main()
{
  CanBus bus("unused");
  RobstrideMotor motor(2, 0xfd, ActuatorType::RS00);
  bus.RegisterMotor(&motor);

  can_frame valid{};
  valid.can_id = CAN_EFF_FLAG | 0x028002fd;
  valid.can_dlc = 8;
  valid.data[6] = 1;
  valid.data[7] = 144;  // 40 C
  for (const auto mask : {CAN_EFF_FLAG, CAN_RTR_FLAG, CAN_ERR_FLAG, 1u}) {
    auto invalid = valid;
    invalid.can_id ^= mask;  // standard, RTR, error or addressed to another host
    bus.DispatchFrame(invalid);
  }
  for (const int dlc : {0, 7, 9}) {
    auto malformed = valid;
    malformed.can_dlc = dlc;
    bus.DispatchFrame(malformed);
  }
  if (motor.state().last_update_ns != 0) {return EXIT_FAILURE;}
  bus.DispatchFrame(valid);
  if (motor.state().temperature != 40.0f) {return EXIT_FAILURE;}
  auto remote = valid;
  remote.can_id |= CAN_RTR_FLAG;
  remote.data[6] = remote.data[7] = 0;
  bus.DispatchFrame(remote);
  if (motor.state().temperature != 40.0f) {return EXIT_FAILURE;}
}
