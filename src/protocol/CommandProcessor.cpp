#include "CommandProcessor.h"
#include "boards/board_registry.h"
#include "ota_updater.h"
#include "version.h"

CommandProcessor::CommandProcessor(ConfigStore& config,
                                   StateMachine& fsm,
                                   MotionController& motion)
    : config_(config), fsm_(fsm), motion_(motion) {}

void CommandProcessor::sendHello(CommandTransport& transport, int32_t cmdId) {
    JsonDocument doc;
    doc["evt"] = "hello";
    if (cmdId >= 0) {
        doc["id"] = cmdId;
    }
    doc["fw"] = FW_VERSION;
    doc["board"] = BOARD_MODEL_NAME;
    doc["state"] = fsm_.stateStr();
    transport.sendJson(doc);
}

void CommandProcessor::sendAckOk(CommandTransport& transport, int32_t id) {
    JsonDocument doc;
    doc["evt"] = "ack";
    doc["id"] = id;
    doc["ok"] = true;
    transport.sendJson(doc);
}

void CommandProcessor::sendAckErr(CommandTransport& transport, int32_t id, const char* err) {
    JsonDocument doc;
    doc["evt"] = "ack";
    doc["id"] = id;
    doc["ok"] = false;
    doc["err"] = err;
    transport.sendJson(doc);
}

void CommandProcessor::processLine(const String& line, CommandTransport& transport) {
    JsonDocument doc;
    const DeserializationError err = deserializeJson(doc, line);
    if (err) {
        sendAckErr(transport, -1, err.c_str());
        return;
    }

    if (!doc.is<JsonObject>()) {
        sendAckErr(transport, -1, "JSON payload must be an object");
        return;
    }

    const int32_t id = doc["id"] | -1;
    const char* cmd = doc["cmd"];
    if (!cmd) {
        sendAckErr(transport, id, "Missing 'cmd' field");
        return;
    }

    if (strcmp(cmd, "ping") == 0) {
        sendHello(transport, id);
        return;
    }

    if (strcmp(cmd, "get_config") == 0) {
        JsonDocument resp;
        resp["evt"] = "ack";
        resp["id"] = id;
        resp["ok"] = true;
        JsonObject cfgObj = resp["config"].to<JsonObject>();
        config_.toJson(cfgObj);
        transport.sendJson(resp);
        return;
    }

    if (strcmp(cmd, "config") == 0) {
        String errOut;
        if (!config_.applyJsonPatch(doc.as<JsonObjectConst>(), errOut)) {
            sendAckErr(transport, id, errOut.c_str());
            return;
        }
        if (!config_.save()) {
            sendAckErr(transport, id, "Failed to persist config to NVS");
            return;
        }
        JsonDocument resp;
        resp["evt"] = "ack";
        resp["id"] = id;
        resp["ok"] = true;
        JsonObject cfgObj = resp["config"].to<JsonObject>();
        config_.toJson(cfgObj);
        transport.sendJson(resp);
        return;
    }

    if (strcmp(cmd, "enable") == 0) {
        if (doc["enabled"].isNull() || !doc["enabled"].is<bool>()) {
            sendAckErr(transport, id, "Missing boolean 'enabled' field");
            return;
        }
        const bool enabled = doc["enabled"].as<bool>();
        motion_.setDriversEnabled(enabled);
        sendAckOk(transport, id);
        return;
    }

    if (strcmp(cmd, "stop") == 0) {
        const bool emergency = doc["emergency"] | false;
        motion_.stop(emergency);
        sendAckOk(transport, id);
        return;
    }

    if (strcmp(cmd, "move_rel") == 0) {
        if (doc["d_az"].isNull() || doc["d_alt"].isNull()) {
            sendAckErr(transport, id, "Missing 'd_az' or 'd_alt' field");
            return;
        }
        const double dAz = doc["d_az"].as<double>();
        const double dAlt = doc["d_alt"].as<double>();
        const char* mode = doc["mode"] | "slew";

        bool isNudge = false;
        if (strcmp(mode, "nudge") == 0) {
            isNudge = true;
        } else if (strcmp(mode, "slew") != 0) {
            sendAckErr(transport, id, "Invalid 'mode' (expected 'slew' or 'nudge')");
            return;
        }

        String errOut;
        if (!motion_.moveRel(id, dAz, dAlt, isNudge, errOut)) {
            sendAckErr(transport, id, errOut.c_str());
            return;
        }
        sendAckOk(transport, id);
        return;
    }

    if (strcmp(cmd, "track") == 0) {
        if (doc["enabled"].isNull() || !doc["enabled"].is<bool>()) {
            sendAckErr(transport, id, "Missing boolean 'enabled' field");
            return;
        }
        const bool enabled = doc["enabled"].as<bool>();
        if (!enabled) {
            motion_.stopTracking();
            sendAckOk(transport, id);
            return;
        }

        const double rateAz = doc["rate_az_arcsec"] | 0.0;
        const double rateAlt = doc["rate_alt_arcsec"] | 0.0;
        String errOut;
        if (!motion_.startTracking(rateAz, rateAlt, errOut)) {
            sendAckErr(transport, id, errOut.c_str());
            return;
        }
        sendAckOk(transport, id);
        return;
    }

    if (strcmp(cmd, "ota_check") == 0) {
        JsonDocument resp;
        String errOut;
        if (!OtaUpdater::checkForUpdate(resp, errOut)) {
            sendAckErr(transport, id, errOut.c_str());
            return;
        }
        resp["evt"] = "ack";
        resp["id"] = id;
        resp["ok"] = true;
        transport.sendJson(resp);
        return;
    }

    if (strcmp(cmd, "ota_update") == 0) {
        const String url = doc["url"] | "";
        const String sha256 = doc["sha256"] | "";
        String errOut;
        // On success, performUpdate emits ota_progress + ack and restarts the ESP32.
        if (!OtaUpdater::performUpdate(url, sha256, motion_, transport, id, errOut)) {
            sendAckErr(transport, id, errOut.c_str());
        }
        return;
    }

    sendAckErr(transport, id, "Unknown command");
}
