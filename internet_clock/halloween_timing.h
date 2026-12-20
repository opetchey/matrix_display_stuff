#pragma once
#include <stdint.h>

constexpr uint32_t HALLOWEEN_CYCLE_MS = 62000;
constexpr uint32_t HALLOWEEN_STAGE_ENDS[10] = {
    7000, 13500, 19500, 25000, 30000, 34500, 38000, 41000, 43000, 44500};
constexpr uint32_t HALLOWEEN_BOO_START = 44500;
constexpr uint32_t HALLOWEEN_DANCE_START = 46000;
constexpr uint32_t HALLOWEEN_TV_START = 52000;
constexpr uint32_t HALLOWEEN_RESTORE_START = 54000;
constexpr uint32_t HALLOWEEN_RESUME_START = 59000;

enum HalloweenBurstKind
{
    BURST_STATIC,
    BURST_BOXES,
    BURST_LINES,
    BURST_TEARS,
    BURST_ARROW,
    BURST_TEXT,
    BURST_DANCE_CORNERS,
    BURST_DANCE_SCREEN,
    HALLOWEEN_BURST_COUNT
};

struct HalloweenBurst
{
    bool initialized = false;
    bool active = false;
    uint32_t started = 0;
    uint32_t duration = 0;
    uint32_t waitStarted = 0;
    uint32_t wait = 0;
};
