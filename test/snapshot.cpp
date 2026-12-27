// SPDX-License-Identifier: Apache-2.0
// g++ -O2 -std=c++17 -pthread -Iinclude test/snapshot.cpp -o /tmp/test_snapshot && /tmp/test_snapshot
#include "robstride_sdk/robstride_motor.hpp"
#include <cstdlib>
#include <thread>

using namespace robstride_sdk;

int main()
{
  RobstrideMotor motor(2, 0xfd, ActuatorType::RS00);
  const uint8_t positive[] = {0x90, 0, 0x90, 0, 0x90, 0, 0, 200};
  const uint8_t negative[] = {0x70, 0, 0x70, 0, 0x70, 0, 0, 100};
  motor.HandleFrame(COMM_MOTOR_FEEDBACK, 0x8002, positive, 8);
  MotorSnapshot sample;
  if (!motor.TryReadSnapshot(sample) || sample.temperature != 20) {return EXIT_FAILURE;}

  std::atomic<bool> done{false};
  std::thread writer([&] {
      for (int i = 0; i < 100000; ++i) {
        motor.HandleFrame(COMM_MOTOR_FEEDBACK, 0x0002, negative, 8);
        motor.HandleFrame(COMM_MOTOR_FEEDBACK, 0x8002, positive, 8);
      }
      done = true;
    });

  bool valid = true;
  do {
    const auto previous = sample;
    if (!motor.TryReadSnapshot(sample)) {
      valid &= sample.last_update_ns == previous.last_update_ns;
    }
    const bool pos = sample.position > 0;
    valid &= (sample.velocity > 0) == pos && (sample.torque > 0) == pos;
    valid &= sample.temperature == (pos ? 20 : 10) && sample.run_state == (pos ? 2 : 0);
  } while (!done);
  writer.join();
  if (!valid || !motor.TryReadSnapshot(sample) || sample.position <= 0) {return EXIT_FAILURE;}
}
