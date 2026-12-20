#include "include/SplineRuntime.h"
#include <string.h>
#include <math.h>

#define SPLINE_DEFAULT_FILE "Splines.txt"

// Global Spline Library shared between Editor and Standalone Runtime
SplineLibrary g_splineLib;

// Helper 1: Clamp float between fMin and fMax
static float fClampFloat(float fVal, float fMin, float fMax)
{
    if (fVal < fMin) return fMin;
    if (fVal > fMax) return fMax;
    return fVal;
}

// Helper 2: Smooth Hermite ease-in / ease-out curve (3t^2 - 2t^3)
static float fSmoothStep(float fT)
{
    fT = fClampFloat(fT, 0.0f, 1.0f);
    return fT * fT * (3.0f - 2.0f * fT);
}

// Helper 3: Shortest-arc angle interpolation (prevents 350 deg -> 10 deg spinning backward)
static float fLerpAngle(float fStartDeg, float fEndDeg, float fT)
{
    float fDiff = fmodf(fEndDeg - fStartDeg, 360.0f);

    if (fDiff > 180.0f)  fDiff -= 360.0f;
    if (fDiff < -180.0f) fDiff += 360.0f;

    return fStartDeg + fDiff * fT;
}

// Helper 4: 1D Catmull-Rom cubic spline interpolation across 4 control values
static float fCatmullRom(float fP0, float fP1, float fP2, float fP3, float fT)
{
    float fT2 = fT * fT;
    float fT3 = fT2 * fT;

    float fA = -0.5f * fP0 + 1.5f * fP1 - 1.5f * fP2 + 0.5f * fP3;
    float fB =  1.0f * fP0 - 2.5f * fP1 + 2.0f * fP2 - 0.5f * fP3;
    float fC = -0.5f * fP0 + 0.5f * fP2;
    float fD =  1.0f * fP1;

    return (fA * fT3) + (fB * fT2) + (fC * fT) + fD;
}

// Helper 5: Recompute camera orthonormal vectors (fFront, fRight, fUp) from fAngle[2]
static void vSplineUpdateCameraVectors(Camera* pCam)
{
    float fYawRad   = DEGREES_TO_RADIANS(pCam->fAngle[YAW]);
    float fPitchRad = DEGREES_TO_RADIANS(pCam->fAngle[PITCH]);

    pCam->fFront[0] = cosf(fYawRad) * cosf(fPitchRad);
    pCam->fFront[1] = sinf(fPitchRad);
    pCam->fFront[2] = sinf(fYawRad) * cosf(fPitchRad);

    float fFrontLen = sqrtf(
        (pCam->fFront[0] * pCam->fFront[0]) +
        (pCam->fFront[1] * pCam->fFront[1]) +
        (pCam->fFront[2] * pCam->fFront[2])
    );

    if (fFrontLen > 0.00001f)
    {
        pCam->fFront[0] /= fFrontLen;
        pCam->fFront[1] /= fFrontLen;
        pCam->fFront[2] /= fFrontLen;
    }

    // fRight = cross(fFront, g_fCameraCeilingDir)
    pCam->fRight[0] = (pCam->fFront[1] * g_fCameraCeilingDir[2]) - (pCam->fFront[2] * g_fCameraCeilingDir[1]);
    pCam->fRight[1] = (pCam->fFront[2] * g_fCameraCeilingDir[0]) - (pCam->fFront[0] * g_fCameraCeilingDir[2]);
    pCam->fRight[2] = (pCam->fFront[0] * g_fCameraCeilingDir[1]) - (pCam->fFront[1] * g_fCameraCeilingDir[0]);

    float fRightLen = sqrtf(
        (pCam->fRight[0] * pCam->fRight[0]) +
        (pCam->fRight[1] * pCam->fRight[1]) +
        (pCam->fRight[2] * pCam->fRight[2])
    );

    if (fRightLen > 0.00001f)
    {
        pCam->fRight[0] /= fRightLen;
        pCam->fRight[1] /= fRightLen;
        pCam->fRight[2] /= fRightLen;
    }

    // fUp = cross(fRight, fFront)
    pCam->fUp[0] = (pCam->fRight[1] * pCam->fFront[2]) - (pCam->fRight[2] * pCam->fFront[1]);
    pCam->fUp[1] = (pCam->fRight[2] * pCam->fFront[0]) - (pCam->fRight[0] * pCam->fFront[2]);
    pCam->fUp[2] = (pCam->fRight[0] * pCam->fFront[1]) - (pCam->fRight[1] * pCam->fFront[0]);
}

void vSplineInit(CameraSpline* pSpline, const char* pszName)
{
    if (!pSpline)
        return;

    memset(pSpline, 0, sizeof(CameraSpline));

    if (pszName && pszName[0] != '\0')
    {
        strncpy_s(pSpline->szName, sizeof(pSpline->szName), pszName, _TRUNCATE);
    }
    else
    {
        strcpy_s(pSpline->szName, sizeof(pSpline->szName), "UntitledSpline");
    }

    pSpline->iKeyframeCount   = 0;
    pSpline->fDuration        = 5.0f;
    pSpline->fFov             = 45.0f;
    pSpline->fNearZ           = 0.05f;
    pSpline->fFarZ            = 100.0f;
    pSpline->bLoop            = FALSE;
    pSpline->bSmoothEase      = TRUE;
    pSpline->bSteadyDirection = FALSE;
    pSpline->bIsEnabled       = TRUE;
}

BOOL bSplineAddKeyframe(CameraSpline* pSpline, const Camera* pCam, float fHoldDuration)
{
    if (!pSpline || !pCam)
        return FALSE;

    if (pSpline->iKeyframeCount >= SPLINE_MAX_POINTS)
        return FALSE;

    SplineKeyframe* pKey = &pSpline->aKeyframes[pSpline->iKeyframeCount];

    pKey->fPosition[0]  = pCam->fPosition[0];
    pKey->fPosition[1]  = pCam->fPosition[1];
    pKey->fPosition[2]  = pCam->fPosition[2];
    pKey->fFront[0]     = pCam->fFront[0];
    pKey->fFront[1]     = pCam->fFront[1];
    pKey->fFront[2]     = pCam->fFront[2];
    pKey->fAngle[YAW]   = pCam->fAngle[YAW];
    pKey->fAngle[PITCH] = pCam->fAngle[PITCH];
    pKey->fFov          = pCam->fFov;
    pKey->fHoldDuration = (fHoldDuration > 0.0f) ? fHoldDuration : 0.0f;

    pSpline->iKeyframeCount++;
    return TRUE;
}

void vSplineEvalCatmullRomPoint(const float fP0[3], const float fP1[3], const float fP2[3], const float fP3[3], float fT, float fOutPos[3])
{
    if (!fP0 || !fP1 || !fP2 || !fP3 || !fOutPos)
        return;

    fOutPos[0] = fCatmullRom(fP0[0], fP1[0], fP2[0], fP3[0], fT);
    fOutPos[1] = fCatmullRom(fP0[1], fP1[1], fP2[1], fP3[1], fT);
    fOutPos[2] = fCatmullRom(fP0[2], fP1[2], fP2[2], fP3[2], fT);
}

void vSplineEvaluate(const CameraSpline* pSpline, float fNormalizedT, Camera* pOutCam)
{
    if (!pSpline || !pOutCam || pSpline->iKeyframeCount <= 0)
        return;

    // Clamp per-spline lens parameters to safe projection ranges
    float fSafeFov   = fClampFloat(pSpline->fFov, 10.0f, 120.0f);
    float fSafeNearZ = (pSpline->fNearZ > 0.001f) ? pSpline->fNearZ : 0.05f;
    float fSafeFarZ  = (pSpline->fFarZ > fSafeNearZ + 0.1f) ? pSpline->fFarZ : (fSafeNearZ + 100.0f);

    // Single keyframe fallback: snap directly to keyframe 0
    if (pSpline->iKeyframeCount == 1)
    {
        const SplineKeyframe* pOnly = &pSpline->aKeyframes[0];
        pOutCam->fPosition[0]  = pOnly->fPosition[0];
        pOutCam->fPosition[1]  = pOnly->fPosition[1];
        pOutCam->fPosition[2]  = pOnly->fPosition[2];
        pOutCam->fAngle[YAW]   = pOnly->fAngle[YAW];
        pOutCam->fAngle[PITCH] = pOnly->fAngle[PITCH];
        pOutCam->fFov          = fSafeFov;
        pOutCam->fNearZ        = fSafeNearZ;
        pOutCam->fFarZ         = fSafeFarZ;
        vSplineUpdateCameraVectors(pOutCam);
        return;
    }

    // 1. Clamp and optionally apply smooth ease-in/out curve
    float fT = fClampFloat(fNormalizedT, 0.0f, 1.0f);
    if (pSpline->bSmoothEase == TRUE)
    {
        fT = fSmoothStep(fT);
    }

    // 2. Map global t (0..1) into active segment index and local segment fraction (0..1)
    int   iSegmentCount = pSpline->iKeyframeCount - 1;
    float fScaledT      = fT * (float)iSegmentCount;
    int   iSeg          = (int)fScaledT;

    if (iSeg >= iSegmentCount)
        iSeg = iSegmentCount - 1;

    float fLocalT = fScaledT - (float)iSeg;

    // 3. Pick 4 Catmull-Rom control indices (clamping endpoints cleanly)
    int iIdx1 = iSeg;
    int iIdx2 = iSeg + 1;
    int iIdx0 = (iIdx1 > 0) ? (iIdx1 - 1) : iIdx1;
    int iIdx3 = (iIdx2 + 1 < pSpline->iKeyframeCount) ? (iIdx2 + 1) : iIdx2;

    const SplineKeyframe* pK0 = &pSpline->aKeyframes[iIdx0];
    const SplineKeyframe* pK1 = &pSpline->aKeyframes[iIdx1];
    const SplineKeyframe* pK2 = &pSpline->aKeyframes[iIdx2];
    const SplineKeyframe* pK3 = &pSpline->aKeyframes[iIdx3];

    // 4. Evaluate smooth Catmull-Rom position along X, Y, Z
    vSplineEvalCatmullRomPoint(pK0->fPosition, pK1->fPosition, pK2->fPosition, pK3->fPosition, fLocalT, pOutCam->fPosition);

    // 5. Evaluate orientation (steady lock vs shortest-arc interpolation) and per-spline lens
    if (pSpline->bSteadyDirection == TRUE)
    {
        const SplineKeyframe* pFirst = &pSpline->aKeyframes[0];
        pOutCam->fAngle[YAW]   = pFirst->fAngle[YAW];
        pOutCam->fAngle[PITCH] = fClampFloat(pFirst->fAngle[PITCH], -89.0f, 89.0f);
    }
    else
    {
        pOutCam->fAngle[YAW]   = fLerpAngle(pK1->fAngle[YAW], pK2->fAngle[YAW], fLocalT);
        pOutCam->fAngle[PITCH] = fClampFloat(LERP(pK1->fAngle[PITCH], pK2->fAngle[PITCH], fLocalT), -89.0f, 89.0f);
    }

    pOutCam->fFov   = fSafeFov;
    pOutCam->fNearZ = fSafeNearZ;
    pOutCam->fFarZ  = fSafeFarZ;

    // 6. Rebuild orthonormal vectors from evaluated angles
    vSplineUpdateCameraVectors(pOutCam);
}

void vSplineLibInit(void)
{
    memset(&g_splineLib, 0, sizeof(SplineLibrary));
    g_splineLib.iSplineCount = 0;
    g_splineLib.bLoopQueue   = FALSE;
}

BOOL bSplineStackPush(const CameraSpline* pSpline)
{
    if (!pSpline || pSpline->iKeyframeCount < 2)
        return FALSE;

    if (g_splineLib.iSplineCount >= SPLINE_MAX_QUEUE)
        return FALSE;

    g_splineLib.aSplines[g_splineLib.iSplineCount] = *pSpline;
    g_splineLib.iSplineCount++;
    return TRUE;
}

BOOL bSplineStackPop(void)
{
    if (g_splineLib.iSplineCount <= 0)
        return FALSE;

    g_splineLib.iSplineCount--;
    memset(&g_splineLib.aSplines[g_splineLib.iSplineCount], 0, sizeof(CameraSpline));
    return TRUE;
}

BOOL bSplineLibSaveToFile(const char* pszFilePath)
{
    const char* pszTargetFile = (pszFilePath && pszFilePath[0] != '\0') ? pszFilePath : SPLINE_DEFAULT_FILE;

    FILE* pFile = NULL;
    if (fopen_s(&pFile, pszTargetFile, "w") != 0 || !pFile)
        return FALSE;

    fprintf(pFile, "CSPLINE_LIB_V1\n");
    fprintf(pFile, "LOOP_QUEUE %d\n", g_splineLib.bLoopQueue ? 1 : 0);
    fprintf(pFile, "SPLINE_COUNT %d\n", g_splineLib.iSplineCount);

    for (int s = 0; s < g_splineLib.iSplineCount; ++s)
    {
        const CameraSpline* pSp = &g_splineLib.aSplines[s];
        fprintf(pFile, "SPLINE %s %.4f %.4f %.4f %.4f %d %d %d %d %d\n",
                pSp->szName,
                pSp->fDuration,
                pSp->fFov,
                pSp->fNearZ,
                pSp->fFarZ,
                pSp->bLoop ? 1 : 0,
                pSp->bSmoothEase ? 1 : 0,
                pSp->bSteadyDirection ? 1 : 0,
                pSp->bIsEnabled ? 1 : 0,
                pSp->iKeyframeCount);

        for (int k = 0; k < pSp->iKeyframeCount; ++k)
        {
            const SplineKeyframe* pKey = &pSp->aKeyframes[k];
            fprintf(pFile, "KEY %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n",
                    pKey->fPosition[0], pKey->fPosition[1], pKey->fPosition[2],
                    pKey->fFront[0],    pKey->fFront[1],    pKey->fFront[2],
                    pKey->fAngle[YAW],  pKey->fAngle[PITCH],
                    pKey->fFov,         pKey->fHoldDuration);
        }
    }

    fclose(pFile);
    return TRUE;
}

BOOL bSplineLibLoadFromFile(const char* pszFilePath)
{
    const char* pszTargetFile = (pszFilePath && pszFilePath[0] != '\0') ? pszFilePath : SPLINE_DEFAULT_FILE;

    FILE* pFile = NULL;
    if (fopen_s(&pFile, pszTargetFile, "r") != 0 || !pFile)
        return FALSE;

    char szHeader[32] = { 0 };
    if (fscanf_s(pFile, "%31s", szHeader, (unsigned)sizeof(szHeader)) != 1 || strcmp(szHeader, "CSPLINE_LIB_V1") != 0)
    {
        fclose(pFile);
        return FALSE;
    }

    vSplineLibInit();

    int iLoopQueue   = 0;
    int iSplineCount = 0;

    fscanf_s(pFile, " LOOP_QUEUE %d", &iLoopQueue);
    fscanf_s(pFile, " SPLINE_COUNT %d", &iSplineCount);

    g_splineLib.bLoopQueue = (iLoopQueue != 0) ? TRUE : FALSE;
    if (iSplineCount > SPLINE_MAX_QUEUE)
        iSplineCount = SPLINE_MAX_QUEUE;

    for (int s = 0; s < iSplineCount; ++s)
    {
        CameraSpline* pSp = &g_splineLib.aSplines[s];
        vSplineInit(pSp, "LoadedSpline");

        int iLoop = 0, iEase = 1, iSteady = 0, iEnabled = 1, iKeyCount = 0;
        int iReadHeader = fscanf_s(
            pFile,
            " SPLINE %63s %f %f %f %f %d %d %d %d %d",
            pSp->szName, (unsigned)sizeof(pSp->szName),
            &pSp->fDuration, &pSp->fFov, &pSp->fNearZ, &pSp->fFarZ,
            &iLoop, &iEase, &iSteady, &iEnabled, &iKeyCount
        );

        if (iReadHeader != 10)
            break;

        pSp->bLoop            = (iLoop != 0)    ? TRUE : FALSE;
        pSp->bSmoothEase      = (iEase != 0)    ? TRUE : FALSE;
        pSp->bSteadyDirection = (iSteady != 0)  ? TRUE : FALSE;
        pSp->bIsEnabled       = (iEnabled != 0) ? TRUE : FALSE;

        if (iKeyCount > SPLINE_MAX_POINTS)
            iKeyCount = SPLINE_MAX_POINTS;

        for (int k = 0; k < iKeyCount; ++k)
        {
            SplineKeyframe* pKey = &pSp->aKeyframes[k];
            int iReadKey = fscanf_s(
                pFile,
                " KEY %f %f %f %f %f %f %f %f %f %f",
                &pKey->fPosition[0], &pKey->fPosition[1], &pKey->fPosition[2],
                &pKey->fFront[0],    &pKey->fFront[1],    &pKey->fFront[2],
                &pKey->fAngle[YAW],  &pKey->fAngle[PITCH],
                &pKey->fFov,         &pKey->fHoldDuration
            );

            if (iReadKey != 10)
                break;

            pSp->iKeyframeCount++;
        }

        if (pSp->iKeyframeCount >= 2)
        {
            g_splineLib.iSplineCount++;
        }
    }

    fclose(pFile);
    return (g_splineLib.iSplineCount > 0) ? TRUE : FALSE;
}

void vSplinePlayerInit(SplinePlayer* pPlayer)
{
    if (!pPlayer)
        return;

    memset(pPlayer, 0, sizeof(SplinePlayer));
    pPlayer->iQueueCount   = 0;
    pPlayer->iCurrentIndex = 0;
    pPlayer->fElapsedTime  = 0.0f;
    pPlayer->bIsPlaying    = FALSE;
    pPlayer->bIsPaused     = FALSE;
    pPlayer->bLoopQueue    = FALSE;
}

void vSplinePlayerClear(SplinePlayer* pPlayer)
{
    vSplinePlayerInit(pPlayer);
}

BOOL bSplinePlayerEnqueue(SplinePlayer* pPlayer, const CameraSpline* pSpline)
{
    if (!pPlayer || !pSpline)
        return FALSE;

    if (pPlayer->iQueueCount >= SPLINE_MAX_QUEUE || pSpline->iKeyframeCount < 2)
        return FALSE;

    pPlayer->aQueue[pPlayer->iQueueCount] = *pSpline;
    pPlayer->iQueueCount++;
    return TRUE;
}

void vSplineQueueStartFromLib(SplinePlayer* pPlayer)
{
    if (!pPlayer)
        return;

    vSplinePlayerClear(pPlayer);
    pPlayer->bLoopQueue = g_splineLib.bLoopQueue;

    // Enqueue all checked splines in FIFO order (0 -> iSplineCount - 1)
    for (int i = 0; i < g_splineLib.iSplineCount; ++i)
    {
        if (g_splineLib.aSplines[i].bIsEnabled == TRUE && g_splineLib.aSplines[i].iKeyframeCount >= 2)
        {
            bSplinePlayerEnqueue(pPlayer, &g_splineLib.aSplines[i]);
        }
    }

    vSplinePlayerPlay(pPlayer);
}

void vSplinePlayerPlay(SplinePlayer* pPlayer)
{
    if (!pPlayer || pPlayer->iQueueCount <= 0)
        return;

    if (pPlayer->bIsPaused == TRUE)
    {
        pPlayer->bIsPaused = FALSE;
        return;
    }

    pPlayer->iCurrentIndex = 0;
    pPlayer->fElapsedTime  = 0.0f;
    pPlayer->bIsPlaying    = TRUE;
    pPlayer->bIsPaused     = FALSE;
}

void vSplinePlayerStop(SplinePlayer* pPlayer)
{
    if (!pPlayer)
        return;

    pPlayer->bIsPlaying    = FALSE;
    pPlayer->bIsPaused     = FALSE;
    pPlayer->fElapsedTime  = 0.0f;
    pPlayer->iCurrentIndex = 0;
}

void vSplinePlayerStep(SplinePlayer* pPlayer, Camera* pCam, float fDeltaTime)
{
    if (!pPlayer || !pCam)
        return;

    if (pPlayer->bIsPlaying == FALSE || pPlayer->bIsPaused == TRUE)
        return;

    if (pPlayer->iCurrentIndex < 0 || pPlayer->iCurrentIndex >= pPlayer->iQueueCount)
    {
        pPlayer->bIsPlaying = FALSE;
        return;
    }

    CameraSpline* pActive = &pPlayer->aQueue[pPlayer->iCurrentIndex];
    float fDuration = (pActive->fDuration > 0.0001f) ? pActive->fDuration : 0.0001f;

    // 1. Advance playback clock
    pPlayer->fElapsedTime += fDeltaTime;

    // 2. Check if current spline reached the end
    if (pPlayer->fElapsedTime >= fDuration)
    {
        if (pActive->bLoop == TRUE)
        {
            pPlayer->fElapsedTime = fmodf(pPlayer->fElapsedTime, fDuration);
        }
        else
        {
            // Evaluate final frame at exact t = 1.0 before advancing queue
            vSplineEvaluate(pActive, 1.0f, pCam);
            vCameraSyncTargets(pCam);

            pPlayer->iCurrentIndex++;
            pPlayer->fElapsedTime = 0.0f;

            if (pPlayer->iCurrentIndex >= pPlayer->iQueueCount)
            {
                if (pPlayer->bLoopQueue == TRUE)
                {
                    pPlayer->iCurrentIndex = 0;
                }
                else
                {
                    pPlayer->bIsPlaying    = FALSE;
                    pPlayer->iCurrentIndex = 0;
                    return;
                }
            }

            pActive   = &pPlayer->aQueue[pPlayer->iCurrentIndex];
            fDuration = (pActive->fDuration > 0.0001f) ? pActive->fDuration : 0.0001f;
        }
    }

    // 3. Evaluate current spline pose and sync Camera targets
    float fProgress = pPlayer->fElapsedTime / fDuration;
    vSplineEvaluate(pActive, fProgress, pCam);
    vCameraSyncTargets(pCam);
}

float fSplinePlayerGetProgress(const SplinePlayer* pPlayer)
{
    if (!pPlayer)
        return 0.0f;

    if (pPlayer->iCurrentIndex < 0 || pPlayer->iCurrentIndex >= pPlayer->iQueueCount)
        return 0.0f;

    const CameraSpline* pActiveSpline = &pPlayer->aQueue[pPlayer->iCurrentIndex];
    if (pActiveSpline->fDuration <= 0.0001f)
        return 0.0f;

    float fProgress = pPlayer->fElapsedTime / pActiveSpline->fDuration;

    if (fProgress < 0.0f) fProgress = 0.0f;
    if (fProgress > 1.0f) fProgress = 1.0f;

    return fProgress;
}