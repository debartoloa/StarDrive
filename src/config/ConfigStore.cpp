#include "ConfigStore.h"
#include <Preferences.h>

namespace {
// ESP32 NVS keys must be <= 15 characters.
constexpr const char* K_M_STEPS   = "m_steps";
constexpr const char* K_USTEPS    = "usteps";
constexpr const char* K_T_MOT_AZ  = "t_mot_az";
constexpr const char* K_T_WHL_AZ  = "t_whl_az";
constexpr const char* K_T_MOT_ALT = "t_mot_al";
constexpr const char* K_T_WHL_ALT = "t_whl_al";
constexpr const char* K_OVR_AZ    = "ovr_az";
constexpr const char* K_OVR_ALT   = "ovr_al";
constexpr const char* K_MAX_SPD   = "max_spd";
constexpr const char* K_ACCEL     = "accel";
constexpr const char* K_INV_AZ    = "inv_az";
constexpr const char* K_INV_ALT   = "inv_al";
constexpr const char* K_SETTLE    = "settle";
} // namespace

void ConfigStore::load() {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, true)) {
        resetDefaults();
        return;
    }

    cfg_.motor_steps_rev = prefs.getUShort(K_M_STEPS, 200);
    cfg_.microsteps = prefs.getUShort(K_USTEPS, 16);

    cfg_.teeth_motor_az = prefs.getUShort(K_T_MOT_AZ, 20);
    cfg_.teeth_wheel_az = prefs.getUShort(K_T_WHL_AZ, 200);

    cfg_.teeth_motor_alt = prefs.getUShort(K_T_MOT_ALT, 20);
    cfg_.teeth_wheel_alt = prefs.getUShort(K_T_WHL_ALT, 200);

    cfg_.steps_per_deg_override_az = prefs.getDouble(K_OVR_AZ, 0.0);
    cfg_.steps_per_deg_override_alt = prefs.getDouble(K_OVR_ALT, 0.0);

    cfg_.max_speed_deg_s = prefs.getFloat(K_MAX_SPD, 2.0f);
    cfg_.accel_deg_s2 = prefs.getFloat(K_ACCEL, 1.2f);

    cfg_.inv_az = prefs.getBool(K_INV_AZ, false);
    cfg_.inv_alt = prefs.getBool(K_INV_ALT, false);

    cfg_.settle_ms = prefs.getULong(K_SETTLE, 300);

    prefs.end();

    // Sanity guards against corrupted NVS values
    if (cfg_.motor_steps_rev == 0) cfg_.motor_steps_rev = 200;
    if (cfg_.microsteps == 0) cfg_.microsteps = 16;
    if (cfg_.teeth_motor_az == 0) cfg_.teeth_motor_az = 20;
    if (cfg_.teeth_wheel_az == 0) cfg_.teeth_wheel_az = 200;
    if (cfg_.teeth_motor_alt == 0) cfg_.teeth_motor_alt = 20;
    if (cfg_.teeth_wheel_alt == 0) cfg_.teeth_wheel_alt = 200;
    if (cfg_.max_speed_deg_s <= 0.0f) cfg_.max_speed_deg_s = 2.0f;
    if (cfg_.accel_deg_s2 <= 0.0f) cfg_.accel_deg_s2 = 1.2f;
}

bool ConfigStore::save() {
    Preferences prefs;
    if (!prefs.begin(NVS_NAMESPACE, false)) {
        return false;
    }

    prefs.putUShort(K_M_STEPS, cfg_.motor_steps_rev);
    prefs.putUShort(K_USTEPS, cfg_.microsteps);

    prefs.putUShort(K_T_MOT_AZ, cfg_.teeth_motor_az);
    prefs.putUShort(K_T_WHL_AZ, cfg_.teeth_wheel_az);

    prefs.putUShort(K_T_MOT_ALT, cfg_.teeth_motor_alt);
    prefs.putUShort(K_T_WHL_ALT, cfg_.teeth_wheel_alt);

    prefs.putDouble(K_OVR_AZ, cfg_.steps_per_deg_override_az);
    prefs.putDouble(K_OVR_ALT, cfg_.steps_per_deg_override_alt);

    prefs.putFloat(K_MAX_SPD, cfg_.max_speed_deg_s);
    prefs.putFloat(K_ACCEL, cfg_.accel_deg_s2);

    prefs.putBool(K_INV_AZ, cfg_.inv_az);
    prefs.putBool(K_INV_ALT, cfg_.inv_alt);

    prefs.putULong(K_SETTLE, cfg_.settle_ms);

    prefs.end();
    return true;
}

void ConfigStore::resetDefaults() {
    cfg_ = MechanicalConfig{};
}

double ConfigStore::stepsPerDegAz() const {
    if (cfg_.steps_per_deg_override_az > 0.0) {
        return cfg_.steps_per_deg_override_az;
    }
    const double ratio = static_cast<double>(cfg_.teeth_wheel_az) /
                         static_cast<double>(cfg_.teeth_motor_az);
    return (static_cast<double>(cfg_.motor_steps_rev) *
            static_cast<double>(cfg_.microsteps) * ratio) / 360.0;
}

double ConfigStore::stepsPerDegAlt() const {
    if (cfg_.steps_per_deg_override_alt > 0.0) {
        return cfg_.steps_per_deg_override_alt;
    }
    const double ratio = static_cast<double>(cfg_.teeth_wheel_alt) /
                         static_cast<double>(cfg_.teeth_motor_alt);
    return (static_cast<double>(cfg_.motor_steps_rev) *
            static_cast<double>(cfg_.microsteps) * ratio) / 360.0;
}

void ConfigStore::toJson(JsonObject obj) const {
    obj["motor_steps_rev"] = cfg_.motor_steps_rev;
    obj["microsteps"] = cfg_.microsteps;

    obj["teeth_motor_az"] = cfg_.teeth_motor_az;
    obj["teeth_wheel_az"] = cfg_.teeth_wheel_az;

    obj["teeth_motor_alt"] = cfg_.teeth_motor_alt;
    obj["teeth_wheel_alt"] = cfg_.teeth_wheel_alt;

    obj["steps_per_deg_override_az"] = cfg_.steps_per_deg_override_az;
    obj["steps_per_deg_override_alt"] = cfg_.steps_per_deg_override_alt;

    obj["steps_per_deg_az"] = stepsPerDegAz();
    obj["steps_per_deg_alt"] = stepsPerDegAlt();

    obj["max_speed_deg_s"] = cfg_.max_speed_deg_s;
    obj["accel_deg_s2"] = cfg_.accel_deg_s2;

    obj["inv_az"] = cfg_.inv_az;
    obj["inv_alt"] = cfg_.inv_alt;

    obj["settle_ms"] = cfg_.settle_ms;
}

bool ConfigStore::applyJsonPatch(JsonObjectConst patch, String& errOut) {
    MechanicalConfig next = cfg_;

    if (!patch["motor_steps_rev"].isNull()) {
        int32_t v = patch["motor_steps_rev"].as<int32_t>();
        if (v < 1 || v > 10000) {
            errOut = "motor_steps_rev out of range (1..10000)";
            return false;
        }
        next.motor_steps_rev = static_cast<uint16_t>(v);
    }

    if (!patch["microsteps"].isNull()) {
        int32_t v = patch["microsteps"].as<int32_t>();
        if (v < 1 || v > 256) {
            errOut = "microsteps out of range (1..256)";
            return false;
        }
        next.microsteps = static_cast<uint16_t>(v);
    }

    if (!patch["teeth_motor_az"].isNull()) {
        int32_t v = patch["teeth_motor_az"].as<int32_t>();
        if (v < 1 || v > 5000) {
            errOut = "teeth_motor_az out of range (1..5000)";
            return false;
        }
        next.teeth_motor_az = static_cast<uint16_t>(v);
    }

    if (!patch["teeth_wheel_az"].isNull()) {
        int32_t v = patch["teeth_wheel_az"].as<int32_t>();
        if (v < 1 || v > 50000) {
            errOut = "teeth_wheel_az out of range (1..50000)";
            return false;
        }
        next.teeth_wheel_az = static_cast<uint16_t>(v);
    }

    if (!patch["teeth_motor_alt"].isNull()) {
        int32_t v = patch["teeth_motor_alt"].as<int32_t>();
        if (v < 1 || v > 5000) {
            errOut = "teeth_motor_alt out of range (1..5000)";
            return false;
        }
        next.teeth_motor_alt = static_cast<uint16_t>(v);
    }

    if (!patch["teeth_wheel_alt"].isNull()) {
        int32_t v = patch["teeth_wheel_alt"].as<int32_t>();
        if (v < 1 || v > 50000) {
            errOut = "teeth_wheel_alt out of range (1..50000)";
            return false;
        }
        next.teeth_wheel_alt = static_cast<uint16_t>(v);
    }

    if (!patch["steps_per_deg_override_az"].isNull()) {
        double v = patch["steps_per_deg_override_az"].as<double>();
        if (v < 0.0 || v > 100000.0) {
            errOut = "steps_per_deg_override_az out of range (0..100000)";
            return false;
        }
        next.steps_per_deg_override_az = v;
    }

    if (!patch["steps_per_deg_override_alt"].isNull()) {
        double v = patch["steps_per_deg_override_alt"].as<double>();
        if (v < 0.0 || v > 100000.0) {
            errOut = "steps_per_deg_override_alt out of range (0..100000)";
            return false;
        }
        next.steps_per_deg_override_alt = v;
    }

    if (!patch["max_speed_deg_s"].isNull()) {
        float v = patch["max_speed_deg_s"].as<float>();
        if (v <= 0.0f || v > 180.0f) {
            errOut = "max_speed_deg_s out of range (0..180]";
            return false;
        }
        next.max_speed_deg_s = v;
    }

    if (!patch["accel_deg_s2"].isNull()) {
        float v = patch["accel_deg_s2"].as<float>();
        if (v <= 0.0f || v > 180.0f) {
            errOut = "accel_deg_s2 out of range (0..180]";
            return false;
        }
        next.accel_deg_s2 = v;
    }

    if (!patch["inv_az"].isNull()) {
        next.inv_az = patch["inv_az"].as<bool>();
    }

    if (!patch["inv_alt"].isNull()) {
        next.inv_alt = patch["inv_alt"].as<bool>();
    }

    if (!patch["settle_ms"].isNull()) {
        int32_t v = patch["settle_ms"].as<int32_t>();
        if (v < 0 || v > 10000) {
            errOut = "settle_ms out of range (0..10000)";
            return false;
        }
        next.settle_ms = static_cast<uint32_t>(v);
    }

    cfg_ = next;
    return true;
}
