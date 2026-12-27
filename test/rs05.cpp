// SPDX-License-Identifier: Apache-2.0
// g++ -std=c++17 -Iinclude test/rs05.cpp -o /tmp/test_rs05 && /tmp/test_rs05
// CAN 2.0 RS05 manual 260713, Type 1, Type 2, iq_ref and limit_cur.
#include "robstride_sdk/robstride_motor.hpp"
#include <cstdlib>

using namespace robstride_sdk;

int main()
{
  RobstrideMotor motor(2, 0xfd, ActuatorType::RS05);
  if (motor.limits().current_max != 11.0) {return EXIT_FAILURE;}
  for (const int sign : {-1, 1}) {
    const auto cmd = motor.EncodeMotionCommand(0, sign * 25.0f, 0, 0, sign * 5.5f);
    const unsigned velocity = (cmd.data[2] << 8) | cmd.data[3];
    const unsigned torque = (cmd.can_id >> 8) & 0xffff;
    if (velocity != (sign > 0 ? 0xbfffu : 0x3fffu) || torque != (sign > 0 ? 65535u : 0u)) {
      return EXIT_FAILURE;
    }

    const uint8_t byte = sign > 0 ? 0xff : 0;
    const uint8_t reply[] = {0x80, 0, byte, byte, byte, byte, 0, 0};
    motor.HandleFrame(COMM_MOTOR_FEEDBACK, 2, reply, sizeof(reply));
    if (motor.state().velocity != sign * 50.0f || motor.state().torque != sign * 5.5f) {
      return EXIT_FAILURE;
    }
  }
}
