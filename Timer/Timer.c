#include "include/Timer.h"

EngineTimer g_timer;

void InitTimer(EngineTimer* pTimer)
{
    // Obj exists?
    if (!pTimer) 
        return;

    // If not then Intialise
    QueryPerformanceFrequency(&pTimer->liFrequency);
    QueryPerformanceCounter(&pTimer->liStartTime);
    pTimer->liLastFrameTime = pTimer->liStartTime;

    // Feed the values
    pTimer->fDeltaTime = 0.016f;
    pTimer->fTotalTime = 0.0f;
    pTimer->fFps       = 60.0f;
}

void UpdateTimer(EngineTimer* pTimer)
{
    if (!pTimer || pTimer->liFrequency.QuadPart == 0) 
        return;

    LARGE_INTEGER liCurrentTime;
    QueryPerformanceCounter(&liCurrentTime);

    double dFrequency = (double)pTimer->liFrequency.QuadPart;

    // 1. Compute elapsed seconds since last frame
    float fDt = (float)((double)(liCurrentTime.QuadPart - pTimer->liLastFrameTime.QuadPart) / dFrequency);
    pTimer->liLastFrameTime = liCurrentTime;

    // 2. Clamp delta time to prevent huge jumps when dragging the window or pausing
    if (fDt > 0.1f)    
        fDt = 0.1f;
    
    if (fDt < 0.0001f) 
        fDt = 0.0001f;

    pTimer->fDeltaTime = fDt;

    // 3. Compute total elapsed seconds since startup
    pTimer->fTotalTime = (float)((double)(liCurrentTime.QuadPart - pTimer->liStartTime.QuadPart) / dFrequency);

    // 4. Compute smoothed FPS
    float fInstantFps = 1.0f / fDt;
    pTimer->fFps = pTimer->fFps + (fInstantFps - pTimer->fFps) * 0.1f;
}