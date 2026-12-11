#include "OtaManager.h"
#include "transport/WifiTransport.h"

#if STARDRIVE_ENABLE_WIFI
#include <ArduinoOTA.h>
#endif

void OtaManager::prepareForOta(MotionController& motion) {
    motion.stop(true);
    motion.setDriversEnabled(false);
}

void OtaManager::begin(MotionController& motion) {
#if STARDRIVE_ENABLE_WIFI
    ArduinoOTA.onStart([&motion]() {
        prepareForOta(motion);
    });
    ArduinoOTA.onEnd([]() {
        ESP.restart();
    });
    ArduinoOTA.begin();
#else
    (void)motion;
#endif
}

void OtaManager::handle() {
#if STARDRIVE_ENABLE_WIFI
    ArduinoOTA.handle();
#endif
}
