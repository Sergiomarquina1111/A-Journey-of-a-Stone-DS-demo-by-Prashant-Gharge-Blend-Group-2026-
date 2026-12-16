#include "include/Camera.h"

// General / Shared Camera Controller Properties
BOOL  g_bCameraMouseLocked      = TRUE;
BOOL  g_bCameraFirstMouseFrame  = TRUE;
float g_fCameraWalkSpeed        = 3.5f;   // World units per second
float g_fCameraMouseSensitivity = 0.1f;   // Degrees per mouse pixel
float g_fCameraSmoothness       = 12.0f;  // Damping rate (higher = snappier response)
float g_fCameraCeilingDir[3]    = { 0.0f, 1.0f, 0.0f };

// Private smoothing targets (kept out of Camera struct to keep instances lean)
static float s_fTargetPosition[3] = { 0.0f, 0.0f, 0.0f };
static float s_fTargetAngle[2]    = { -90.0f, 0.0f };

// Helper 1: Normalize a 3D vector to unit length (1.0)
static void vMakeLengthOne(float fArrow[3])
{
    float fLength = sqrtf((fArrow[0] * fArrow[0]) + (fArrow[1] * fArrow[1]) + (fArrow[2] * fArrow[2]));

    if (fLength > 0.00001f)
    {
        fArrow[0] /= fLength;
        fArrow[1] /= fLength;
        fArrow[2] /= fLength;
    }
}

// Helper 2: Cross product perpendicular to fArrowA and fArrowB
static void vFindPerpendicularArrow(float fResult[3], const float fArrowA[3], const float fArrowB[3])
{
    fResult[0] = (fArrowA[1] * fArrowB[2]) - (fArrowA[2] * fArrowB[1]);
    fResult[1] = (fArrowA[2] * fArrowB[0]) - (fArrowA[0] * fArrowB[2]);
    fResult[2] = (fArrowA[0] * fArrowB[1]) - (fArrowA[1] * fArrowB[0]);
}

// Recompute orthonormal basis vectors (fFront, fRight, fUp) from fAngle[2]
static void vUpdateCameraArrows(Camera* pCam)
{
    // Convert Angles in Radian First
    float fYawRad   = DEGREES_TO_RADIANS(pCam->fAngle[YAW]);
    float fPitchRad = DEGREES_TO_RADIANS(pCam->fAngle[PITCH]);

    // Calculate Speherical Cartesia Co-ordinates
    pCam->fFront[0] = cosf(fYawRad) * cosf(fPitchRad);
    pCam->fFront[1] = sinf(fPitchRad);
    pCam->fFront[2] = sinf(fYawRad) * cosf(fPitchRad);
    
    // Normalization from (N) === (1)
    vMakeLengthOne(pCam->fFront);

    // Calculate Cross Product of Right Vector for A and D movements and Update
    vFindPerpendicularArrow(pCam->fRight, pCam->fFront, g_fCameraCeilingDir);

    // Normalise the Same Thing
    vMakeLengthOne(pCam->fRight);

    // Calculate the Up Vectors for W and S Movements and mouse movements as well and update
    vFindPerpendicularArrow(pCam->fUp, pCam->fRight, pCam->fFront);
    vMakeLengthOne(pCam->fUp);
}

void vCameraInit(Camera* pCam, float fStartX, float fStartY, float fStartZ , float width , float height)
{
    // Function Protos
    void vCameraSyncTargets(const Camera* pCam);

    // Error Handling
    if (!pCam) 
        return;

    // Global Variables
    g_bCameraMouseLocked     = TRUE;
    g_bCameraFirstMouseFrame = TRUE;

    // Initialise Camera Position
    pCam->fPosition[0] = fStartX;
    pCam->fPosition[1] = fStartY;
    pCam->fPosition[2] = fStartZ;

    // Initialise Kuthe [X-Range] and Kiti [Y-range]
    pCam->fAngle[YAW]   = -90.0f;
    pCam->fAngle[PITCH] =   0.0f;

    // Default lens / projection values
    pCam->fFov         = 45.0f;
    pCam->fAspectRatio = width / height;
    pCam->fNearZ       = 0.05f;
    pCam->fFarZ        = 100.0f;

    vCameraSyncTargets(pCam);
    vUpdateCameraArrows(pCam);
}

void vCameraSyncTargets(const Camera* pCam)
{
    // Error Handler
    if (!pCam) 
        return;

    // To Instantly catch up the camera target position and match accordingly
    s_fTargetPosition[0]  = pCam->fPosition[0];
    s_fTargetPosition[1]  = pCam->fPosition[1];
    s_fTargetPosition[2]  = pCam->fPosition[2];

    // To instantly catch Kuthe and Kiti
    s_fTargetAngle[YAW]   = pCam->fAngle[YAW];
    s_fTargetAngle[PITCH] = pCam->fAngle[PITCH];
}

void vCameraSetProjection(Camera* pCam, float* fFov, float* fAspectRatio, float* fNearZ, float* fFarZ)
{
    if (!pCam) 
        return;

    pCam->fFov         = *fFov;
    pCam->fAspectRatio = *fAspectRatio;
    pCam->fNearZ       = *fNearZ;
    pCam->fFarZ        = *fFarZ;

}

void vCameraToggleMouseLock(void)
{
    g_bCameraMouseLocked = !g_bCameraMouseLocked;

    if (g_bCameraMouseLocked == TRUE)
    {
        g_bCameraFirstMouseFrame = TRUE;
        ShowCursor(FALSE);
    }
    else
    {
        ShowCursor(TRUE);
    }
}

void vCameraUpdate(Camera* pCam, float fDeltaTime)
{
    if (!pCam) 
        return;

    // 1. Handle Mouse Look using Win32 GetActiveWindow() automatically (no stored HWND needed)
    HWND hActiveWnd = GetActiveWindow();
    
    if (g_bCameraMouseLocked == TRUE && hActiveWnd != NULL)
    {
        // Get Current Window Resolution
        RECT rcClient;
        GetClientRect(hActiveWnd, &rcClient);

        // For On screen Plotting
        POINT ptCenter;
        ptCenter.x = (rcClient.right - rcClient.left) / 2;
        ptCenter.y = (rcClient.bottom - rcClient.top) / 2;
        
        // Send Point on the Screen
        ClientToScreen(hActiveWnd, &ptCenter);


        if (g_bCameraFirstMouseFrame == TRUE)
        {
            SetCursorPos(ptCenter.x, ptCenter.y);
            g_bCameraFirstMouseFrame = FALSE;
        }
        else
        {
            POINT ptCurrent;
            GetCursorPos(&ptCurrent);

            float fMouseDeltaX = (float)(ptCurrent.x - ptCenter.x);
            float fMouseDeltaY = (float)(ptCenter.y - ptCurrent.y);

            if (fMouseDeltaX != 0.0f || fMouseDeltaY != 0.0f)
            {
                s_fTargetAngle[YAW]   += fMouseDeltaX * g_fCameraMouseSensitivity;
                s_fTargetAngle[PITCH] += fMouseDeltaY * g_fCameraMouseSensitivity;

                // Handling Asymtotic Situation
                if (s_fTargetAngle[PITCH] > 89.0f)  
                    s_fTargetAngle[PITCH] = 89.0f;
                if (s_fTargetAngle[PITCH] < -89.0f) 
                    s_fTargetAngle[PITCH] = -89.0f;

                SetCursorPos(ptCenter.x, ptCenter.y);
            }
        }
    }

    // 2. Frame-rate independent WASD movement (distance = speed * fDeltaTime)
    float fMoveStep = g_fCameraWalkSpeed * fDeltaTime;

    if (GetAsyncKeyState('W') & 0x8000)
    {
        s_fTargetPosition[0] += pCam->fFront[0] * fMoveStep;
        s_fTargetPosition[1] += pCam->fFront[1] * fMoveStep;
        s_fTargetPosition[2] += pCam->fFront[2] * fMoveStep;
    }
    if (GetAsyncKeyState('S') & 0x8000)
    {
        s_fTargetPosition[0] -= pCam->fFront[0] * fMoveStep;
        s_fTargetPosition[1] -= pCam->fFront[1] * fMoveStep;
        s_fTargetPosition[2] -= pCam->fFront[2] * fMoveStep;
    }
    if (GetAsyncKeyState('A') & 0x8000)
    {
        s_fTargetPosition[0] -= pCam->fRight[0] * fMoveStep;
        s_fTargetPosition[1] -= pCam->fRight[1] * fMoveStep;
        s_fTargetPosition[2] -= pCam->fRight[2] * fMoveStep;
    }
    if (GetAsyncKeyState('D') & 0x8000)
    {
        s_fTargetPosition[0] += pCam->fRight[0] * fMoveStep;
        s_fTargetPosition[1] += pCam->fRight[1] * fMoveStep;
        s_fTargetPosition[2] += pCam->fRight[2] * fMoveStep;
    }

   // 3. Frame-rate independent exponential smoothing factor: 1 - exp(-smoothness * dt)
    float fBlend = 1.0f - expf(-g_fCameraSmoothness * fDeltaTime);

    pCam->fPosition[0]  = LERP(pCam->fPosition[0], s_fTargetPosition[0], fBlend);
    pCam->fPosition[1]  = LERP(pCam->fPosition[1], s_fTargetPosition[1], fBlend);
    pCam->fPosition[2]  = LERP(pCam->fPosition[2], s_fTargetPosition[2], fBlend);

    pCam->fAngle[YAW]   = LERP(pCam->fAngle[YAW],   s_fTargetAngle[YAW],   fBlend);
    pCam->fAngle[PITCH] = LERP(pCam->fAngle[PITCH], s_fTargetAngle[PITCH], fBlend);

    vUpdateCameraArrows(pCam);
}

void vCameraApply(const Camera* pCam)
{
    if (!pCam) return;

    gluLookAt
    (
        // Where Camera is Looking
        (GLdouble)pCam->fPosition[0],
        (GLdouble)pCam->fPosition[1],
        (GLdouble)pCam->fPosition[2],
        // Where Camera is Targeting (Center = Position + Front)
        (GLdouble)(pCam->fPosition[0] + pCam->fFront[0]), 
        (GLdouble)(pCam->fPosition[1] + pCam->fFront[1]), 
        (GLdouble)(pCam->fPosition[2] + pCam->fFront[2]),
        // Where head is tilting (Up Vector)
        (GLdouble)pCam->fUp[0],
        (GLdouble)pCam->fUp[1],
        (GLdouble)pCam->fUp[2]
    );
}