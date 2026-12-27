// SPDX-License-Identifier: Apache-2.0
// g++ -std=c++17 -Iinclude test/nonfinite.cpp -o /tmp/test_finite && /tmp/test_finite
#include "robstride_sdk/robstride_motor.hpp"
#include <cstdlib>
#include <limits>

using namespace robstride_sdk;

int main()
{
  RobstrideMotor motor(2, 0xfd, ActuatorType::RS00);
  using F = std::numeric_limits<float>;
  for (const float invalid : {F::quiet_NaN(), F::infinity(), -F::infinity()}) {
    for (int i = 0; i < 5; ++i) {
      float x[5]{};
      x[i] = invalid;
      try {
        motor.EncodeMotionCommand(x[0], x[1], x[2], x[3], x[4]);
        return EXIT_FAILURE;
      } catch (const std::invalid_argument &) {}
    }
    try {
      motor.EncodeParamWriteFloat(ParamIndex::IQ_REF, invalid);
      return EXIT_FAILURE;
    } catch (const std::invalid_argument &) {}
  }
  // Finite out-of-range values still saturate.
  const auto cmd = motor.EncodeMotionCommand(0, 0, 0, 0, 100.0f);
  if ((cmd.can_id & CAN_EFF_MASK) != 0x01ffff02) {return EXIT_FAILURE;}
}
