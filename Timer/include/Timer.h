#ifndef TIMER_H
#define TIMER_H

#include <windows.h>

typedef struct EngineTimer
{
    LARGE_INTEGER liFrequency;      // Hardware ticks per second
    LARGE_INTEGER liStartTime;      // Tick count when timer_init() was called
    LARGE_INTEGER liLastFrameTime;  // Tick count on the previous frame

    float fDeltaTime;               // Seconds elapsed since last frame (clamped)
    float fTotalTime;               // Total seconds elapsed since timer_init()
    float fFps;                     // Smoothed frames per second
} EngineTimer;

// Global timer instance
extern EngineTimer g_timer;

// Macro Functions

// Single-line Getter Macros
#define TIMER_GET_DELTA(pTimer) ((pTimer) ? (pTimer)->fDeltaTime : 0.016f)
#define TIMER_GET_TOTAL(pTimer) ((pTimer) ? (pTimer)->fTotalTime : 0.0f)
#define TIMER_GET_FPS(pTimer)   ((pTimer) ? (pTimer)->fFps       : 60.0f)

// Pure C API
void  InitTimer(EngineTimer* pTimer);
void  UpdateTimer(EngineTimer* pTimer);

#endif // TIMER_H