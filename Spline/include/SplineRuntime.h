#ifndef SPLINE_RUNTIME_H
#define SPLINE_RUNTIME_H

#include <windows.h>
#include <stdio.h>
#include "../../Camera/include/Camera.h"

#define SPLINE_MAX_POINTS     128
#define SPLINE_MAX_QUEUE      32
#define SPLINE_MAX_PATH_LEN   260

// Single control point / keyframe along a camera path
typedef struct SplineKeyframe
{
    float fPosition[3];     // Eye world position (X, Y, Z)
    float fFront[3];        // Forward direction snapshot for gizmo rendering
    float fAngle[2];        // Camera orientation in degrees: [YAW], [PITCH]
    float fFov;             // Lens vertical field of view in degrees (e.g., 45.0f)
    float fHoldDuration;    // Optional pause time in seconds at this keyframe
} SplineKeyframe;

// Complete saved camera spline asset
typedef struct CameraSpline
{
    char           szName[64];                       // Human-readable shot name
    SplineKeyframe aKeyframes[SPLINE_MAX_POINTS];    // Ordered list of control points
    int            iKeyframeCount;                   // Active number of keyframes (>= 2 to play)
    float          fDuration;                        // Total flight time in seconds
    float          fFov;                             // Per-spline vertical field of view in degrees
    float          fNearZ;                           // Per-spline near clipping plane
    float          fFarZ;                            // Per-spline far clipping plane
    BOOL           bLoop;                            // TRUE = repeat this spline continuously
    BOOL           bSmoothEase;                      // TRUE = smooth ease-in/out, FALSE = linear
    BOOL           bSteadyDirection;                 // TRUE = keep initial orientation fixed (no rotation)
    BOOL           bIsEnabled;                       // TRUE = checked for FIFO queue playback
} CameraSpline;
// LIFO Stack + Multi-Spline Library persisted in "Splines.txt"
typedef struct SplineLibrary
{
    CameraSpline aSplines[SPLINE_MAX_QUEUE];         // Stack of saved splines (0 = bottom, count-1 = top)
    int          iSplineCount;                       // Total splines currently in library
    BOOL         bLoopQueue;                         // TRUE = repeat checked FIFO queue continuously
} SplineLibrary;

// Sequencer playback queue for chaining checked splines back-to-back (FIFO)
typedef struct SplinePlayer
{
    CameraSpline aQueue[SPLINE_MAX_QUEUE];           // Active splines queued in playback order
    int          iQueueCount;                        // Total shots queued
    int          iCurrentIndex;                      // Index of currently playing spline
    float        fElapsedTime;                       // Elapsed seconds inside current spline
    BOOL         bIsPlaying;                         // TRUE while actively driving Camera
    BOOL         bIsPaused;                          // TRUE when playback is temporarily frozen
    BOOL         bLoopQueue;                         // TRUE = loop entire queue from index 0
} SplinePlayer;

// Global Spline Library shared between Editor and Runtime
extern SplineLibrary g_splineLib;

// Single-line Getter Macro
#define SPLINE_IS_PLAYING(pPlayer)  ((pPlayer) ? (pPlayer)->bIsPlaying : FALSE)

#ifdef __cplusplus
extern "C" {
#endif

// Core Spline API (Hungarian Notation, Zero Underscores)
void  vSplineInit(CameraSpline* pSpline, const char* pszName);
BOOL  bSplineAddKeyframe(CameraSpline* pSpline, const Camera* pCam, float fHoldDuration);
void  vSplineEvalCatmullRomPoint(const float fP0[3], const float fP1[3], const float fP2[3], const float fP3[3], float fT, float fOutPos[3]);
void  vSplineEvaluate(const CameraSpline* pSpline, float fNormalizedT, Camera* pOutCam);

// LIFO Stack & "Splines.txt" Library API
void  vSplineLibInit(void);
BOOL  bSplineStackPush(const CameraSpline* pSpline);
BOOL  bSplineStackPop(void);
BOOL  bSplineLibSaveToFile(const char* pszFilePath);
BOOL  bSplineLibLoadFromFile(const char* pszFilePath);

// FIFO Queue Player API
void  vSplinePlayerInit(SplinePlayer* pPlayer);
void  vSplinePlayerClear(SplinePlayer* pPlayer);
BOOL  bSplinePlayerEnqueue(SplinePlayer* pPlayer, const CameraSpline* pSpline);
void  vSplineQueueStartFromLib(SplinePlayer* pPlayer);
void  vSplinePlayerPlay(SplinePlayer* pPlayer);
void  vSplinePlayerStop(SplinePlayer* pPlayer);
void  vSplinePlayerStep(SplinePlayer* pPlayer, Camera* pCam, float fDeltaTime);
float fSplinePlayerGetProgress(const SplinePlayer* pPlayer);

#ifdef __cplusplus
}
#endif

#endif // SPLINE_RUNTIME_H