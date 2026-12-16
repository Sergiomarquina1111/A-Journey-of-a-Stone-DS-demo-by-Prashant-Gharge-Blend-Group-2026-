#ifndef CAMERA_H
#define CAMERA_H

#include <windows.h>
#include <gl/GL.h>
#include <gl/GLU.h>
#include <math.h>

#ifndef PI
#define PI 3.14159265358979323846f
#endif

// Angle array index macros
#define YAW   0   // Horizontal angle index (left / right)
#define PITCH 1   // Vertical angle index   (up / down)

// Single-line helper macros
#define DEGREES_TO_RADIANS(fDegrees) ((fDegrees) * (PI / 180.0f))
#define CAMERA_CLEANUP()             ShowCursor(TRUE)
#define LERP(fA, fB, fT)             ((fA) + ((fB) - (fA)) * (fT))

// Lean per-camera instance data (spatial pose & lens projection only)
typedef struct Camera
{
    // Spatial Pose
    float fPosition[3];     // Eye position (X, Y, Z)
    float fFront[3];        // Forward look unit vector
    float fRight[3];        // Right-shoulder unit vector
    float fUp[3];           // Local up unit vector
    float fAngle[2];        // Orientation angles in degrees: [YAW], [PITCH]

    // Lens / Projection Properties
    float fFov;             // Vertical field of view in degrees (e.g., 45.0f)
    float fAspectRatio;     // Viewport width / height ratio
    float fNearZ;           // Near clipping plane (e.g., 0.05f)
    float fFarZ;            // Far clipping plane (e.g., 100.0f)
} Camera;

// General / Shared Camera Controller Properties (no HWND stored anywhere)
extern BOOL  g_bCameraMouseLocked;
extern BOOL  g_bCameraFirstMouseFrame;
extern float g_fCameraWalkSpeed;
extern float g_fCameraMouseSensitivity;
extern float g_fCameraSmoothness;
extern float g_fCameraCeilingDir[3];

#ifdef __cplusplus
extern "C" {
#endif

// Plug-and-Play Public API (Hungarian Notation)
void vCameraInit(Camera* pCam, float fStartX, float fStartY, float fStartZ, float width, float height);
void vCameraSyncTargets(const Camera* pCam);
void vCameraSetProjection(Camera* pCam, float* fFov, float* fAspectRatio, float* fNearZ, float* fFarZ);
void vCameraUpdate(Camera* pCam, float fDeltaTime);
void vCameraApply(const Camera* pCam);
void vCameraToggleMouseLock(void);

#ifdef __cplusplus
}
#endif

#endif // CAMERA_H