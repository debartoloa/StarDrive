#include "ota_updater.h"
#include "boards/board_registry.h"
#include "version.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <mbedtls/sha256.h>

namespace {
String bytesToHexLower(const uint8_t* buf, size_t len) {
    static constexpr char HEX_CHARS[] = "0123456789abcdef";
    String out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out += HEX_CHARS[(buf[i] >> 4) & 0x0F];
        out += HEX_CHARS[buf[i] & 0x0F];
    }
    return out;
}

void emitOtaProgress(CommandTransport& transport, int pct) {
    JsonDocument doc;
    doc["evt"] = "ota_progress";
    doc["pct"] = pct;
    transport.sendJson(doc);
}

void emitOtaAck(CommandTransport& transport, int32_t cmdId, bool ok, const char* err = nullptr) {
    JsonDocument doc;
    doc["evt"] = "ack";
    doc["id"] = cmdId;
    doc["ok"] = ok;
    if (err != nullptr) {
        doc["err"] = err;
    }
    transport.sendJson(doc);
}

bool isNewerSemver(const String& remote, const String& current) {
    int rMaj = 0, rMin = 0, rPat = 0;
    int cMaj = 0, cMin = 0, cPat = 0;
    sscanf(remote.c_str(), "%d.%d.%d", &rMaj, &rMin, &rPat);
    sscanf(current.c_str(), "%d.%d.%d", &cMaj, &cMin, &cPat);
    if (rMaj != cMaj) return rMaj > cMaj;
    if (rMin != cMin) return rMin > cMin;
    return rPat > cPat;
}
} // namespace

String OtaUpdater::defaultMetadataUrl() {
    String url = GITHUB_RAW_BASE;
    url += BOARD_ENV_NAME;
    url += "/ota_version.json";
    return url;
}

String OtaUpdater::defaultFirmwareUrl() {
    String url = GITHUB_RAW_BASE;
    url += BOARD_ENV_NAME;
    url += "/firmware.bin";
    return url;
}

bool OtaUpdater::checkForUpdate(JsonDocument& resultDoc, String& errOut) {
    if (WiFi.status() != WL_CONNECTED) {
        errOut = "Wi-Fi not connected (OTA requires active network connection)";
        return false;
    }

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(10000);

    const String metaUrl = defaultMetadataUrl();
    if (!http.begin(client, metaUrl)) {
        errOut = "Failed to initialize HTTPS client for ota_version.json";
        return false;
    }

    const int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        errOut = String("HTTP error fetching ota_version.json: ") + String(httpCode);
        http.end();
        return false;
    }

    const String payload = http.getString();
    http.end();

    JsonDocument meta;
    const DeserializationError jErr = deserializeJson(meta, payload);
    if (jErr) {
        errOut = String("Invalid ota_version.json: ") + jErr.c_str();
        return false;
    }

    const String remoteVersion = meta["version"] | "";
    const String remoteBoard = meta["board"] | "";
    const String firmwareUrl = meta["firmware_url"] | "";
    const String sha256 = meta["sha256"] | "";

    if (remoteVersion.length() == 0 || firmwareUrl.length() == 0) {
        errOut = "Incomplete ota_version.json metadata";
        return false;
    }

    if (remoteBoard.length() > 0 && remoteBoard != BOARD_ENV_NAME && remoteBoard != BOARD_MODEL_NAME) {
        errOut = String("Board mismatch in metadata: expected ") + BOARD_ENV_NAME + ", got " + remoteBoard;
        return false;
    }

    resultDoc["board"] = BOARD_MODEL_NAME;
    resultDoc["board_env"] = BOARD_ENV_NAME;
    resultDoc["current_fw"] = FW_VERSION;
    resultDoc["remote_fw"] = remoteVersion;
    resultDoc["update_available"] = isNewerSemver(remoteVersion, FW_VERSION);
    resultDoc["firmware_url"] = firmwareUrl;
    if (sha256.length() > 0) {
        resultDoc["sha256"] = sha256;
    }
    return true;
}

bool OtaUpdater::performUpdate(const String& url,
                               const String& expectedSha256,
                               MotionController& motion,
                               CommandTransport& transport,
                               int32_t cmdId,
                               String& errOut) {
    // Safety first: stop motion and disable TMC2209 drivers before any network/flash activity.
    motion.stop(true);
    motion.setDriversEnabled(false);

    if (WiFi.status() != WL_CONNECTED) {
        errOut = "Wi-Fi not connected (OTA requires active network connection)";
        return false;
    }

    const String targetUrl = url.length() > 0 ? url : defaultFirmwareUrl();
    if (!targetUrl.startsWith("http://") && !targetUrl.startsWith("https://")) {
        errOut = "Invalid OTA URL (must start with http:// or https://)";
        return false;
    }

    WiFiClientSecure secureClient;
    WiFiClient plainClient;
    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(15000);

    bool begun = false;
    if (targetUrl.startsWith("https://")) {
        secureClient.setInsecure();
        begun = http.begin(secureClient, targetUrl);
    } else {
        begun = http.begin(plainClient, targetUrl);
    }

    if (!begun) {
        errOut = "Failed to initialize HTTP client for OTA download";
        return false;
    }

    const int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        errOut = String("HTTP error downloading firmware: ") + String(httpCode);
        http.end();
        return false;
    }

    const int contentLength = http.getSize();
    if (contentLength <= 0) {
        errOut = "Server returned empty or unknown firmware Content-Length";
        http.end();
        return false;
    }

    if (!Update.begin(static_cast<size_t>(contentLength))) {
        errOut = String("Update.begin failed: ") + Update.errorString();
        http.end();
        return false;
    }

    mbedtls_sha256_context shaCtx;
    mbedtls_sha256_init(&shaCtx);
    mbedtls_sha256_starts_ret(&shaCtx, 0);

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buffer[1024];
    int remaining = contentLength;
    int writtenTotal = 0;
    int lastPct = -1;
    uint32_t lastByteMs = millis();

    while (http.connected() && remaining > 0) {
        const size_t avail = stream->available();
        if (avail > 0) {
            const size_t toRead = avail > sizeof(buffer) ? sizeof(buffer) : avail;
            const int readLen = stream->readBytes(buffer, toRead);
            if (readLen > 0) {
                lastByteMs = millis();
                mbedtls_sha256_update_ret(&shaCtx, buffer, static_cast<size_t>(readLen));
                const size_t wrote = Update.write(buffer, static_cast<size_t>(readLen));
                if (wrote != static_cast<size_t>(readLen)) {
                    mbedtls_sha256_free(&shaCtx);
                    Update.abort();
                    http.end();
                    errOut = String("Flash write failed: ") + Update.errorString();
                    return false;
                }
                remaining -= readLen;
                writtenTotal += readLen;

                const int pct = static_cast<int>((static_cast<int64_t>(writtenTotal) * 100) / contentLength);
                if (pct >= lastPct + 5 || pct == 100) {
                    lastPct = pct;
                    emitOtaProgress(transport, pct);
                }
            }
        } else {
            if ((millis() - lastByteMs) > 15000) {
                mbedtls_sha256_free(&shaCtx);
                Update.abort();
                http.end();
                errOut = "OTA download timeout";
                return false;
            }
            delay(1);
        }
    }

    http.end();

    if (writtenTotal != contentLength) {
        mbedtls_sha256_free(&shaCtx);
        Update.abort();
        errOut = "Incomplete OTA download";
        return false;
    }

    uint8_t digest[32];
    mbedtls_sha256_finish_ret(&shaCtx, digest);
    mbedtls_sha256_free(&shaCtx);
    const String computedSha = bytesToHexLower(digest, sizeof(digest));

    if (expectedSha256.length() > 0) {
        String expectedLower = expectedSha256;
        expectedLower.toLowerCase();
        if (computedSha != expectedLower) {
            Update.abort();
            errOut = String("SHA-256 mismatch (computed ") + computedSha.substring(0, 12) + "...)";
            return false;
        }
    }

    if (!Update.end(true)) {
        errOut = String("Update.end failed: ") + Update.errorString();
        return false;
    }

    emitOtaProgress(transport, 100);
    emitOtaAck(transport, cmdId, true);
    delay(250);
    ESP.restart();
    return true;
}
