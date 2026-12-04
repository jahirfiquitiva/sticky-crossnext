#pragma once

#include <BoardConfig.h>

#include <optional>

#if FREEINK_CAP_TEMP_HUMIDITY && !CROSSPOINT_EMULATED
#include <EnvironmentSensor.h>
#endif

// The on-board temperature sensor (SHT40 on the Sticky). Read it from the main task, which owns
// the I2C bus.
class HalEnvironmentSensor {
 public:
  // Degrees Celsius, or nothing on boards without the sensor or when the read fails.
  static std::optional<float> temperatureC() {
#if FREEINK_CAP_TEMP_HUMIDITY && !CROSSPOINT_EMULATED
    static freeink::EnvironmentSensor sensor;
    if (!BoardConfig::hasTempHumidity() || (!sensor.present() && !sensor.begin())) return std::nullopt;
    float tempC = 0, humidityPct = 0;
    if (!sensor.read(tempC, humidityPct)) return std::nullopt;
    return tempC;
#else
    return std::nullopt;
#endif
  }
};
