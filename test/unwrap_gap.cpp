// SPDX-License-Identifier: Apache-2.0
// g++ -std=c++17 -pthread -Iinclude test/unwrap_gap.cpp -o /tmp/test_gap && /tmp/test_gap
#include "robstride_sdk/robstride_motor.hpp"
#include <cstdlib>
#include <thread>

using namespace robstride_sdk;
using namespace std::chrono_literals;

int main()
{
  RobstrideMotor motor(2, 0xfd, ActuatorType::RS00);
  const uint8_t hi[8] = {0xfe};
  const uint8_t lo[8] = {0x02};
  motor.HandleFrame(COMM_MOTOR_FEEDBACK, 2, hi, 8);
  motor.HandleFrame(COMM_MOTOR_FEEDBACK, 2, lo, 8);
  if (motor.state().position < 12.5f) {return EXIT_FAILURE;}
  const auto stamp = motor.state().last_update_ns.load();

  std::this_thread::sleep_for(550ms);
  motor.HandleFrame(COMM_MOTOR_FEEDBACK, 2, lo, 7);
  if (motor.state().last_update_ns != stamp) {return EXIT_FAILURE;}
  const uint8_t fault[4] = {1};
  motor.HandleFrame(COMM_FAULT_FEEDBACK, 2, fault, 4);
  if (!motor.state().fault_present) {return EXIT_FAILURE;}
  std::this_thread::sleep_for(550ms);
  motor.HandleFrame(COMM_MOTOR_FEEDBACK, 2, lo, 8);
  if (motor.state().position > -12.0f) {return EXIT_FAILURE;}
}
