#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

struct MechanicalConfig {
    uint16_t motor_steps_rev = 200;
    uint16_t microsteps = 16;

    uint16_t teeth_motor_az = 20;
    uint16_t teeth_wheel_az = 200;

    uint16_t teeth_motor_alt = 20;
    uint16_t teeth_wheel_alt = 200;

    double steps_per_deg_override_az = 0.0;
    double steps_per_deg_override_alt = 0.0;

    float max_speed_deg_s = 2.0f;
    float accel_deg_s2 = 1.2f;

    bool inv_az = false;
    bool inv_alt = false;

    uint32_t settle_ms = 300;
};

class ConfigStore {
public:
    static constexpr const char* NVS_NAMESPACE = "stardrive";

    void load();
    bool save();
    void resetDefaults();

    const MechanicalConfig& get() const { return cfg_; }

    double stepsPerDegAz() const;
    double stepsPerDegAlt() const;

    void toJson(JsonObject obj) const;
    bool applyJsonPatch(JsonObjectConst patch, String& errOut);

private:
    MechanicalConfig cfg_;
};
