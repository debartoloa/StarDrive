#pragma once

#include "motion/MotionController.h"

class OtaManager {
public:
    // Put steppers and TMC2209 drivers into a safe idle state before flash writes.
    static void prepareForOta(MotionController& motion);

    static void begin(MotionController& motion);
    static void handle();
};
