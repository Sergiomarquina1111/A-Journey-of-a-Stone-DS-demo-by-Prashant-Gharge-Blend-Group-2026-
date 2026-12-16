//================================IMGUI==============================================
#include <windows.h>
#include <gl/GL.h>
#include <gl/GLU.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../ImGUI/imgui.h"
#include "../ImGUI/imgui_impl_win32.h"
#include "../ImGUI/imgui_impl_opengl2.h"

#include "../Camera/include/Camera.h"
#include "../Spline/include/SplineRuntime.h"
#include "include/SplineEditor.h"

#define SPLINE_SAVE_FILE "Splines.txt"

extern Camera camera;

typedef enum SplineEditorMode
{
    SPLINE_MODE_IDLE = 0,
    SPLINE_MODE_DRAWING,
    SPLINE_MODE_EDITING
} SplineEditorMode;

typedef struct CameraSplineEditor
{
    CameraSpline     workingSpline;
    SplineEditorMode eMode;
    int              iSelectedWaypointIndex;
    int              iSelectedSplineIndex;
    float            fSpawnDistance;

    SplinePlayer     queuePlayer;
    Camera           savedCameraState;
} CameraSplineEditor;

CameraSplineEditor g_splineEditor;

static void vScreenToWorldRayPoint(float fMouseX, float fMouseY, float fDistance, float fOutWorldPos[3])
{
    GLint    aiViewport[4];
    GLdouble adModelview[16], adProjection[16];
    glGetIntegerv(GL_VIEWPORT, aiViewport);
    glGetDoublev(GL_MODELVIEW_MATRIX, adModelview);
    glGetDoublev(GL_PROJECTION_MATRIX, adProjection);

    GLdouble dWinX = (GLdouble)fMouseX;
    GLdouble dWinY = (GLdouble)aiViewport[3] - (GLdouble)fMouseY;
    GLdouble dNearX, dNearY, dNearZ, dFarX, dFarY, dFarZ;

    gluUnProject(dWinX, dWinY, 0.0, adModelview, adProjection, aiViewport, &dNearX, &dNearY, &dNearZ);
    gluUnProject(dWinX, dWinY, 1.0, adModelview, adProjection, aiViewport, &dFarX, &dFarY, &dFarZ);

    float afDir[3] = {
        (float)(dFarX - dNearX),
        (float)(dFarY - dNearY),
        (float)(dFarZ - dNearZ)
    };
    float fLen = sqrtf((afDir[0] * afDir[0]) + (afDir[1] * afDir[1]) + (afDir[2] * afDir[2]));

    float fT = (fLen > 0.00001f) ? (fDistance / fLen) : 0.0f;
    fOutWorldPos[0] = LERP((float)dNearX, (float)dFarX, fT);
    fOutWorldPos[1] = LERP((float)dNearY, (float)dFarY, fT);
    fOutWorldPos[2] = LERP((float)dNearZ, (float)dFarZ, fT);
}

static bool bWorldToScreen(const float fWorldPos[3], ImVec2* pOutScreenPos)
{
    GLint    aiViewport[4];
    GLdouble adModelview[16], adProjection[16];
    glGetIntegerv(GL_VIEWPORT, aiViewport);
    glGetDoublev(GL_MODELVIEW_MATRIX, adModelview);
    glGetDoublev(GL_PROJECTION_MATRIX, adProjection);

    GLdouble dWinX, dWinY, dWinZ;
    if (gluProject((GLdouble)fWorldPos[0], (GLdouble)fWorldPos[1], (GLdouble)fWorldPos[2],
                   adModelview, adProjection, aiViewport, &dWinX, &dWinY, &dWinZ) == GL_FALSE)
    {
        return false;
    }

    if (dWinZ < 0.0 || dWinZ > 1.0)
        return false;

    pOutScreenPos->x = (float)dWinX;
    pOutScreenPos->y = (float)((GLdouble)aiViewport[3] - dWinY);
    return true;
}

static void vAddWaypointFromCamera(CameraSpline* pSpline, const Camera* pCam, int* piOutSelectedIdx)
{
    if (!pSpline || !pCam)
        return;

    if (bSplineAddKeyframe(pSpline, pCam, 0.0f) == TRUE && piOutSelectedIdx)
    {
        *piOutSelectedIdx = pSpline->iKeyframeCount - 1;
    }
}

static void vSaveCameraBeforePreview(CameraSplineEditor* pEditor, const Camera* pCam)
{
    if (!pEditor || !pCam)
        return;

    memcpy(&pEditor->savedCameraState, pCam, sizeof(Camera));
}

static void vRestoreCameraAfterPreview(const CameraSplineEditor* pEditor, Camera* pCam)
{
    if (!pEditor || !pCam)
        return;

    memcpy(pCam, &pEditor->savedCameraState, sizeof(Camera));
    vCameraSyncTargets(pCam);
}

static void vRenderAllSplinesIn3DScene(const CameraSplineEditor* pEditor)
{
    // Hide all spline lines & markers while previewing the scene
    if (pEditor->queuePlayer.bIsPlaying == TRUE)
        return;

    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_POINT_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    // 1. Draw all splines currently on the LIFO stack
    for (int iSpline = 0; iSpline < g_splineLib.iSplineCount; ++iSpline)
    {
        const CameraSpline* pSaved = &g_splineLib.aSplines[iSpline];
        if (pSaved->iKeyframeCount < 2)
            continue;

        bool bIsSelectedSpline = (pEditor->eMode != SPLINE_MODE_DRAWING && pEditor->iSelectedSplineIndex == iSpline);

        glLineWidth(bIsSelectedSpline ? 3.5f : (pSaved->bIsEnabled ? 2.5f : 1.5f));
        if (bIsSelectedSpline)
            glColor3f(1.0f, 0.85f, 0.0f);  // Bright gold = selected for editing
        else if (pSaved->bIsEnabled == TRUE)
            glColor3f(0.2f, 1.0f, 0.6f);   // Bright green = checked for FIFO playback
        else
            glColor3f(0.45f, 0.45f, 0.55f); // Dim gray = unchecked

        glBegin(GL_LINE_STRIP);
        for (int i = 0; i < pSaved->iKeyframeCount - 1; ++i)
        {
            int iIdx0 = (i - 1 < 0) ? 0 : (i - 1);
            int iIdx1 = i;
            int iIdx2 = i + 1;
            int iIdx3 = (i + 2 >= pSaved->iKeyframeCount) ? (pSaved->iKeyframeCount - 1) : (i + 2);

            for (int iStep = 0; iStep <= 20; ++iStep)
            {
                float fT = (float)iStep / 20.0f;
                float afPt[3];
                vSplineEvalCatmullRomPoint(
                    pSaved->aKeyframes[iIdx0].fPosition,
                    pSaved->aKeyframes[iIdx1].fPosition,
                    pSaved->aKeyframes[iIdx2].fPosition,
                    pSaved->aKeyframes[iIdx3].fPosition,
                    fT,
                    afPt
                );
                glVertex3f(afPt[0], afPt[1], afPt[2]);
            }
        }
        glEnd();
    }

    // 2. Draw current working spline being drawn (Bright Gold/Yellow)
    const CameraSpline* pActive = &pEditor->workingSpline;
    if (pEditor->eMode == SPLINE_MODE_DRAWING && pActive->iKeyframeCount >= 2)
    {
        glLineWidth(3.5f);
        glColor3f(1.0f, 0.85f, 0.0f);

        glBegin(GL_LINE_STRIP);
        for (int i = 0; i < pActive->iKeyframeCount - 1; ++i)
        {
            int iIdx0 = (i - 1 < 0) ? 0 : (i - 1);
            int iIdx1 = i;
            int iIdx2 = i + 1;
            int iIdx3 = (i + 2 >= pActive->iKeyframeCount) ? (pActive->iKeyframeCount - 1) : (i + 2);

            for (int iStep = 0; iStep <= 24; ++iStep)
            {
                float fT = (float)iStep / 24.0f;
                float afPt[3];
                vSplineEvalCatmullRomPoint(
                    pActive->aKeyframes[iIdx0].fPosition,
                    pActive->aKeyframes[iIdx1].fPosition,
                    pActive->aKeyframes[iIdx2].fPosition,
                    pActive->aKeyframes[iIdx3].fPosition,
                    fT,
                    afPt
                );
                glVertex3f(afPt[0], afPt[1], afPt[2]);
            }
        }
        glEnd();
    }

    // 3. Draw waypoint dots & eye-focus arrows for whichever spline is active (drawing OR selected from stack)
    const CameraSpline* pInspected = NULL;
    if (pEditor->eMode == SPLINE_MODE_DRAWING)
    {
        pInspected = &pEditor->workingSpline;
    }
    else if (pEditor->iSelectedSplineIndex >= 0 && pEditor->iSelectedSplineIndex < g_splineLib.iSplineCount)
    {
        pInspected = &g_splineLib.aSplines[pEditor->iSelectedSplineIndex];
    }

    if (pInspected && pInspected->iKeyframeCount > 0)
    {
        glPointSize(11.0f);
        glBegin(GL_POINTS);
        for (int i = 0; i < pInspected->iKeyframeCount; ++i)
        {
            if (i == pEditor->iSelectedWaypointIndex)
                glColor3f(1.0f, 0.2f, 0.2f);
            else
                glColor3f(0.0f, 0.75f, 1.0f);

            glVertex3fv(pInspected->aKeyframes[i].fPosition);
        }
        glEnd();

        glLineWidth(2.5f);
        glBegin(GL_LINES);
        for (int i = 0; i < pInspected->iKeyframeCount; ++i)
        {
            const SplineKeyframe* pKey = &pInspected->aKeyframes[i];
            if (i == pEditor->iSelectedWaypointIndex)
                glColor3f(1.0f, 0.35f, 0.35f);
            else
                glColor3f(0.2f, 1.0f, 0.4f);

            glVertex3fv(pKey->fPosition);
            glVertex3f(
                pKey->fPosition[0] + pKey->fFront[0] * 2.0f,
                pKey->fPosition[1] + pKey->fFront[1] * 2.0f,
                pKey->fPosition[2] + pKey->fFront[2] * 2.0f
            );
        }
        glEnd();
    }

    glPopAttrib();
}

static void vRenderSplineScreenOverlay(const CameraSplineEditor* pEditor)
{
    // Hide 2D labels & preview lines while previewing the scene
    if (pEditor->queuePlayer.bIsPlaying == TRUE)
        return;

    ImDrawList*         pDrawList = ImGui::GetBackgroundDrawList();
    const CameraSpline* pActive   = &pEditor->workingSpline;

    for (int i = 0; i < pActive->iKeyframeCount; ++i)
    {
        ImVec2 screenPt;
        if (bWorldToScreen(pActive->aKeyframes[i].fPosition, &screenPt))
        {
            ImU32 uRingColor = (i == pEditor->iSelectedWaypointIndex)
                               ? IM_COL32(255, 60, 60, 255)
                               : IM_COL32(0, 180, 255, 255);
            pDrawList->AddCircle(screenPt, 8.0f, uRingColor, 16, 2.0f);

            char szLabel[16];
            snprintf(szLabel, sizeof(szLabel), "P%d", i);
            pDrawList->AddText(
                ImVec2(screenPt.x + 10.0f, screenPt.y - 8.0f),
                IM_COL32(255, 255, 255, 255),
                szLabel
            );
        }
    }

    if (pEditor->eMode == SPLINE_MODE_DRAWING && pActive->iKeyframeCount > 0 && g_bCameraMouseLocked == FALSE)
    {
        ImGuiIO& io = ImGui::GetIO();
        if (!io.WantCaptureMouse)
        {
            float afHoverWorldPos[3];
            vScreenToWorldRayPoint(io.MousePos.x, io.MousePos.y, pEditor->fSpawnDistance, afHoverWorldPos);

            ImVec2       lastScreen, hoverScreen;
            const float* pfLastPos = pActive->aKeyframes[pActive->iKeyframeCount - 1].fPosition;
            if (bWorldToScreen(pfLastPos, &lastScreen) && bWorldToScreen(afHoverWorldPos, &hoverScreen))
            {
                pDrawList->AddLine(lastScreen, hoverScreen, IM_COL32(0, 255, 255, 190), 2.0f);
                pDrawList->AddCircle(hoverScreen, 6.0f, IM_COL32(0, 255, 255, 230), 12, 2.0f);
            }
        }
    }
}

static void vSyncWaypointFrontFromAngles(SplineKeyframe* pKey)
{
    if (!pKey)
        return;

    float fYawRad   = DEGREES_TO_RADIANS(pKey->fAngle[YAW]);
    float fPitchRad = DEGREES_TO_RADIANS(pKey->fAngle[PITCH]);

    pKey->fFront[0] = cosf(fYawRad) * cosf(fPitchRad);
    pKey->fFront[1] = sinf(fPitchRad);
    pKey->fFront[2] = sinf(fYawRad) * cosf(fPitchRad);
}

extern "C" void IMGUI_INIT(HWND ghwnd)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(ghwnd);
    ImGui_ImplOpenGL2_Init();

    memset(&g_splineEditor, 0, sizeof(CameraSplineEditor));
    g_splineEditor.eMode                  = SPLINE_MODE_IDLE;
    g_splineEditor.iSelectedWaypointIndex = -1;
    g_splineEditor.iSelectedSplineIndex   = -1;
    g_splineEditor.fSpawnDistance         = 5.0f;
    vSplineInit(&g_splineEditor.workingSpline, "Spline_1");
    vSplinePlayerInit(&g_splineEditor.queuePlayer);

    if (bSplineLibLoadFromFile(SPLINE_SAVE_FILE) == FALSE)
    {
        vSplineLibInit();
    }
}

extern "C" void IMGUI_DISPLAY(void)
{
    vRenderAllSplinesIn3DScene(&g_splineEditor);

    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGuiIO& io = ImGui::GetIO();

    if (ImGui::IsKeyPressed(ImGuiKey_Tab))
    {
        vCameraToggleMouseLock();
    }

    ImGui::Begin("Camera Spline Stack & FIFO Queue Editor");
        ImGui::Text("Press [TAB] to toggle Free-Look vs Cursor");
        ImGui::Separator();

        // --- CAMERA LENS(Projection) CONTROLS ---
        ImGui::Text("Camera Lens:");
        ImGui::SliderFloat("FOV (deg)", &camera.fFov, 10.0f, 120.0f, "%.1f");
        ImGui::SliderFloat("Z-Near", &camera.fNearZ, 0.01f, 5.0f, "%.3f");
        ImGui::SliderFloat("Z-Far", &camera.fFarZ, 10.0f, 1000.0f, "%.1f");

        if (camera.fNearZ >= camera.fFarZ - 0.1f)
        {
            camera.fNearZ = camera.fFarZ - 0.1f;
        }
        ImGui::Separator();

        // --- SECTION 1: DRAW NEW SPLINE ---
        if (g_splineEditor.eMode != SPLINE_MODE_DRAWING)
        {
            if (ImGui::Button("Start New Spline"))
            {
                if (g_splineEditor.queuePlayer.bIsPlaying == TRUE)
                {
                    vSplinePlayerStop(&g_splineEditor.queuePlayer);
                    vRestoreCameraAfterPreview(&g_splineEditor, &camera);
                }

                char szDefaultName[64];
                snprintf(szDefaultName, sizeof(szDefaultName), "Spline_%d", g_splineLib.iSplineCount + 1);
                vSplineInit(&g_splineEditor.workingSpline, szDefaultName);
                g_splineEditor.iSelectedWaypointIndex = -1;
                g_splineEditor.iSelectedSplineIndex   = -1;
                g_splineEditor.eMode                  = SPLINE_MODE_DRAWING;

                if (g_bCameraMouseLocked == TRUE)
                {
                    vCameraToggleMouseLock();
                }
            }
        }
        else
        {
            ImGui::TextColored(
                ImVec4(0.2f, 1.0f, 0.4f, 1.0f),
                "DRAWING (%d pts):",
                g_splineEditor.workingSpline.iKeyframeCount
            );
            ImGui::InputText("Name", g_splineEditor.workingSpline.szName, sizeof(g_splineEditor.workingSpline.szName));
            ImGui::SliderFloat("Click Spawn Depth", &g_splineEditor.fSpawnDistance, 1.0f, 50.0f);
            ImGui::SliderFloat("Duration (sec)", &g_splineEditor.workingSpline.fDuration, 0.5f, 30.0f);
            ImGui::SliderFloat("Spline FOV (deg)", &g_splineEditor.workingSpline.fFov, 10.0f, 120.0f, "%.1f");
            ImGui::SliderFloat("Spline Z-Near", &g_splineEditor.workingSpline.fNearZ, 0.01f, 5.0f, "%.3f");
            ImGui::SliderFloat("Spline Z-Far", &g_splineEditor.workingSpline.fFarZ, 10.0f, 1000.0f, "%.1f");

            if (g_splineEditor.workingSpline.fNearZ >= g_splineEditor.workingSpline.fFarZ - 0.1f)
            {
                g_splineEditor.workingSpline.fNearZ = g_splineEditor.workingSpline.fFarZ - 0.1f;
            }

            if (g_splineEditor.queuePlayer.bIsPlaying == FALSE)
            {
                camera.fFov   = g_splineEditor.workingSpline.fFov;
                camera.fNearZ = g_splineEditor.workingSpline.fNearZ;
                camera.fFarZ  = g_splineEditor.workingSpline.fFarZ;
            }

            bool bSmoothEase = (g_splineEditor.workingSpline.bSmoothEase == TRUE);
            if (ImGui::Checkbox("Smooth Ease-In/Out", &bSmoothEase))
            {
                g_splineEditor.workingSpline.bSmoothEase = bSmoothEase ? TRUE : FALSE;
            }

            bool bSteadyDir = (g_splineEditor.workingSpline.bSteadyDirection == TRUE);
            if (ImGui::Checkbox("Steady Direction (No Rotation)", &bSteadyDir))
            {
                g_splineEditor.workingSpline.bSteadyDirection = bSteadyDir ? TRUE : FALSE;
            }

            if (ImGui::Button("Capture Camera View [SPACE]") || ImGui::IsKeyPressed(ImGuiKey_Space))
            {
                vAddWaypointFromCamera(&g_splineEditor.workingSpline, &camera, &g_splineEditor.iSelectedWaypointIndex);
            }

            if (g_splineEditor.workingSpline.iKeyframeCount > 0)
            {
                ImGui::SameLine();
                if (ImGui::Button("Undo Point"))
                {
                    g_splineEditor.workingSpline.iKeyframeCount--;
                    g_splineEditor.iSelectedWaypointIndex = g_splineEditor.workingSpline.iKeyframeCount - 1;
                }
            }

            // Finish Spline -> Pushes onto LIFO Stack & saves to Splines.txt
            if (g_splineEditor.workingSpline.iKeyframeCount >= 2)
            {
                if (ImGui::Button("Finish & Push to Stack"))
                {
                    if (bSplineStackPush(&g_splineEditor.workingSpline) == TRUE)
                    {
                        bSplineLibSaveToFile(SPLINE_SAVE_FILE);
                    }
                    vSplineInit(&g_splineEditor.workingSpline, "UntitledSpline");
                    g_splineEditor.iSelectedWaypointIndex = -1;
                    g_splineEditor.eMode                  = SPLINE_MODE_IDLE;

                    camera.fFov   = 45.0f;
                    camera.fNearZ = 0.05f;
                    camera.fFarZ  = 100.0f;
                }
            }
        }

        // --- SECTION 2: LIFO STACK DISPLAY (TOP = NEWEST, BOTTOM = OLDEST) ---
        ImGui::Separator();
        ImGui::Text("Spline Stack (Click a spline to edit its FOV/settings):");

        if (g_splineLib.iSplineCount == 0)
        {
            ImGui::TextDisabled("Stack is empty. Draw a spline above.");
        }
        else
        {
            // Display from Top of Stack (iSplineCount - 1) down to Bottom (0) -> LIFO visual order
            for (int i = g_splineLib.iSplineCount - 1; i >= 0; --i)
            {
                ImGui::PushID(i);
                CameraSpline* pSp = &g_splineLib.aSplines[i];

                bool bChecked = (pSp->bIsEnabled == TRUE);
                if (ImGui::Checkbox("##enabled", &bChecked))
                {
                    pSp->bIsEnabled = bChecked ? TRUE : FALSE;
                    bSplineLibSaveToFile(SPLINE_SAVE_FILE);
                }
                ImGui::SameLine();

                char szRowLabel[160];
                snprintf(
                    szRowLabel,
                    sizeof(szRowLabel),
                    "[#%d] %s (%d pts, %.1fs, FOV %.0f)%s",
                    i + 1,
                    pSp->szName,
                    pSp->iKeyframeCount,
                    pSp->fDuration,
                    pSp->fFov,
                    (i == g_splineLib.iSplineCount - 1) ? " <-- TOP" : ""
                );

                bool bIsSelected = (g_splineEditor.iSelectedSplineIndex == i);
                if (ImGui::Selectable(szRowLabel, bIsSelected))
                {
                    if (bIsSelected)
                    {
                        g_splineEditor.iSelectedSplineIndex = -1;
                        camera.fFov   = 45.0f;
                        camera.fNearZ = 0.05f;
                        camera.fFarZ  = 100.0f;
                    }
                    else
                    {
                        g_splineEditor.iSelectedSplineIndex = i;
                    }
                }
                ImGui::PopID();
            }

            if (ImGui::Button("Pop Top Spline (LIFO)"))
            {
                if (g_splineEditor.queuePlayer.bIsPlaying == TRUE)
                {
                    vSplinePlayerStop(&g_splineEditor.queuePlayer);
                    vRestoreCameraAfterPreview(&g_splineEditor, &camera);
                }
                bSplineStackPop();
                if (g_splineEditor.iSelectedSplineIndex >= g_splineLib.iSplineCount)
                {
                    g_splineEditor.iSelectedSplineIndex = -1;
                    camera.fFov   = 45.0f;
                    camera.fNearZ = 0.05f;
                    camera.fFarZ  = 100.0f;
                }
                bSplineLibSaveToFile(SPLINE_SAVE_FILE);
            }

            // --- SELECTED STACK SPLINE SETTINGS INSPECTOR ---
            if (g_splineEditor.eMode != SPLINE_MODE_DRAWING &&
                g_splineEditor.iSelectedSplineIndex >= 0 &&
                g_splineEditor.iSelectedSplineIndex < g_splineLib.iSplineCount)
            {
                CameraSpline* pSel = &g_splineLib.aSplines[g_splineEditor.iSelectedSplineIndex];
                ImGui::Separator();
                ImGui::TextColored(
                    ImVec4(0.4f, 0.85f, 1.0f, 1.0f),
                    "Editing Stack Spline [#%d]: %s",
                    g_splineEditor.iSelectedSplineIndex + 1,
                    pSel->szName
                );

                bool bDirty = false;
                if (ImGui::InputText("Edit Name", pSel->szName, sizeof(pSel->szName)))
                    bDirty = true;
                if (ImGui::SliderFloat("Edit Duration (sec)", &pSel->fDuration, 0.5f, 30.0f))
                    bDirty = true;
                if (ImGui::SliderFloat("Edit FOV (deg)", &pSel->fFov, 10.0f, 120.0f, "%.1f"))
                    bDirty = true;
                if (ImGui::SliderFloat("Edit Z-Near", &pSel->fNearZ, 0.01f, 5.0f, "%.3f"))
                    bDirty = true;
                if (ImGui::SliderFloat("Edit Z-Far", &pSel->fFarZ, 10.0f, 1000.0f, "%.1f"))
                    bDirty = true;

                if (pSel->fNearZ >= pSel->fFarZ - 0.1f)
                {
                    pSel->fNearZ = pSel->fFarZ - 0.1f;
                }

                if (g_splineEditor.queuePlayer.bIsPlaying == FALSE)
                {
                    camera.fFov   = pSel->fFov;
                    camera.fNearZ = pSel->fNearZ;
                    camera.fFarZ  = pSel->fFarZ;
                }

                bool bSelEase = (pSel->bSmoothEase == TRUE);
                if (ImGui::Checkbox("Edit Smooth Ease-In/Out", &bSelEase))
                {
                    pSel->bSmoothEase = bSelEase ? TRUE : FALSE;
                    bDirty = true;
                }

                bool bSelSteady = (pSel->bSteadyDirection == TRUE);
                if (ImGui::Checkbox("Edit Steady Direction", &bSelSteady))
                {
                    pSel->bSteadyDirection = bSelSteady ? TRUE : FALSE;
                    bDirty = true;
                }

                if (bDirty)
                {
                    bSplineLibSaveToFile(SPLINE_SAVE_FILE);
                }

                if (ImGui::Button("Done Editing Spline"))
                {
                    bSplineLibSaveToFile(SPLINE_SAVE_FILE);
                    g_splineEditor.iSelectedSplineIndex = -1;
                    camera.fFov   = 45.0f;
                    camera.fNearZ = 0.05f;
                    camera.fFarZ  = 100.0f;
                }
            }
        }

        // --- SECTION 3: FIFO QUEUE PREVIEW & SAVE ---
        if (g_splineLib.iSplineCount > 0)
        {
            ImGui::Separator();
            ImGui::Text("FIFO Queue Preview (Plays Checked in Order 1 -> N):");

            if (g_splineEditor.queuePlayer.bIsPlaying == FALSE)
            {
                if (ImGui::Button("Play Checked Queue (Hide Lines)"))
                {
                    vSaveCameraBeforePreview(&g_splineEditor, &camera);
                    vSplineQueueStartFromLib(&g_splineEditor.queuePlayer);
                }
            }
            else
            {
                if (ImGui::Button("Stop Preview"))
                {
                    vSplinePlayerStop(&g_splineEditor.queuePlayer);
                    vRestoreCameraAfterPreview(&g_splineEditor, &camera);
                }
                ImGui::SameLine();
                ImGui::Text("Playing #%d...", g_splineEditor.queuePlayer.iCurrentIndex + 1);
            }

            ImGui::SameLine();
            bool bLoopQueue = (g_splineLib.bLoopQueue == TRUE);
            if (ImGui::Checkbox("Loop Queue", &bLoopQueue))
            {
                g_splineLib.bLoopQueue = bLoopQueue ? TRUE : FALSE;
                bSplineLibSaveToFile(SPLINE_SAVE_FILE);
            }

            if (ImGui::Button("Save to Splines.txt"))
            {
                bSplineLibSaveToFile(SPLINE_SAVE_FILE);
            }
        }

    ImGui::End();

     // --- SEPARATE WINDOW: WAYPOINT & EYE-FOCUS INSPECTOR FOR SELECTED STACK SPLINE ---
    if (g_splineEditor.eMode != SPLINE_MODE_DRAWING &&
        g_splineEditor.iSelectedSplineIndex >= 0 &&
        g_splineEditor.iSelectedSplineIndex < g_splineLib.iSplineCount)
    {
        CameraSpline* pSelSpline = &g_splineLib.aSplines[g_splineEditor.iSelectedSplineIndex];

        if (pSelSpline->iKeyframeCount > 0)
        {
            if (g_splineEditor.iSelectedWaypointIndex < 0 ||
                g_splineEditor.iSelectedWaypointIndex >= pSelSpline->iKeyframeCount)
            {
                g_splineEditor.iSelectedWaypointIndex = 0;
            }

            ImGui::Begin("Spline Waypoint Inspector");
                ImGui::TextColored(
                    ImVec4(1.0f, 0.85f, 0.2f, 1.0f),
                    "Spline [#%d]: %s (%d Waypoints)",
                    g_splineEditor.iSelectedSplineIndex + 1,
                    pSelSpline->szName,
                    pSelSpline->iKeyframeCount
                );

                if (pSelSpline->bSteadyDirection == TRUE)
                {
                    ImGui::TextColored(
                        ImVec4(1.0f, 0.45f, 0.45f, 1.0f),
                        "Note: Steady Direction is ON (eye focus stays locked to P0)."
                    );
                }

                ImGui::Separator();
                ImGui::Text("Select Waypoint:");

                for (int w = 0; w < pSelSpline->iKeyframeCount; ++w)
                {
                    if (w > 0 && (w % 6) != 0)
                        ImGui::SameLine();

                    char szPtBtn[16];
                    snprintf(szPtBtn, sizeof(szPtBtn), "P%d", w);

                    bool bIsPtSelected = (g_splineEditor.iSelectedWaypointIndex == w);
                    if (bIsPtSelected)
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.25f, 0.25f, 1.0f));

                    if (ImGui::Button(szPtBtn))
                    {
                        g_splineEditor.iSelectedWaypointIndex = w;
                    }

                    if (bIsPtSelected)
                        ImGui::PopStyleColor();
                }

                ImGui::Separator();

                int iWpIdx = g_splineEditor.iSelectedWaypointIndex;
                SplineKeyframe* pKey = &pSelSpline->aKeyframes[iWpIdx];
                bool bWpDirty = false;

                ImGui::Text("Editing Waypoint P%d:", iWpIdx);

                if (ImGui::DragFloat3("Position (X, Y, Z)", pKey->fPosition, 0.05f))
                {
                    bWpDirty = true;
                }

                if (ImGui::SliderFloat("Eye Yaw (Left/Right)", &pKey->fAngle[YAW], -360.0f, 360.0f, "%.1f deg"))
                {
                    vSyncWaypointFrontFromAngles(pKey);
                    bWpDirty = true;
                }

                if (ImGui::SliderFloat("Eye Pitch (Up/Down)", &pKey->fAngle[PITCH], -89.0f, 89.0f, "%.1f deg"))
                {
                    vSyncWaypointFrontFromAngles(pKey);
                    bWpDirty = true;
                }

                ImGui::Separator();

                if (ImGui::Button("Look Through Waypoint's Eyes"))
                {
                    camera.fPosition[0]  = pKey->fPosition[0];
                    camera.fPosition[1]  = pKey->fPosition[1];
                    camera.fPosition[2]  = pKey->fPosition[2];
                    camera.fAngle[YAW]   = pKey->fAngle[YAW];
                    camera.fAngle[PITCH] = pKey->fAngle[PITCH];
                    camera.fFov          = pSelSpline->fFov;
                    camera.fNearZ        = pSelSpline->fNearZ;
                    camera.fFarZ         = pSelSpline->fFarZ;
                    vCameraSyncTargets(&camera);
                }

                ImGui::SameLine();

                if (ImGui::Button("Set Waypoint from Camera"))
                {
                    pKey->fPosition[0]  = camera.fPosition[0];
                    pKey->fPosition[1]  = camera.fPosition[1];
                    pKey->fPosition[2]  = camera.fPosition[2];
                    pKey->fAngle[YAW]   = camera.fAngle[YAW];
                    pKey->fAngle[PITCH] = camera.fAngle[PITCH];
                    pKey->fFront[0]     = camera.fFront[0];
                    pKey->fFront[1]     = camera.fFront[1];
                    pKey->fFront[2]     = camera.fFront[2];
                    bWpDirty = true;
                }

                if (ImGui::Button("Save Eyes Only (Keep Position)"))
                {
                    pKey->fAngle[YAW]   = camera.fAngle[YAW];
                    pKey->fAngle[PITCH] = camera.fAngle[PITCH];
                    pKey->fFront[0]     = camera.fFront[0];
                    pKey->fFront[1]     = camera.fFront[1];
                    pKey->fFront[2]     = camera.fFront[2];
                    bWpDirty = true;
                }

                if (bWpDirty)
                {
                    bSplineLibSaveToFile(SPLINE_SAVE_FILE);
                }
            ImGui::End();
        }
    }

    // Right-click waypoint placement in 3D space
    if (g_splineEditor.eMode == SPLINE_MODE_DRAWING && g_bCameraMouseLocked == FALSE && !io.WantCaptureMouse)
    {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) &&
            g_splineEditor.workingSpline.iKeyframeCount < SPLINE_MAX_POINTS)
        {
            SplineKeyframe* pKey = &g_splineEditor.workingSpline.aKeyframes[g_splineEditor.workingSpline.iKeyframeCount];
            vScreenToWorldRayPoint(io.MousePos.x, io.MousePos.y, g_splineEditor.fSpawnDistance, pKey->fPosition);

            pKey->fAngle[YAW]   = camera.fAngle[YAW];
            pKey->fAngle[PITCH] = camera.fAngle[PITCH];
            pKey->fFront[0]     = camera.fFront[0];
            pKey->fFront[1]     = camera.fFront[1];
            pKey->fFront[2]     = camera.fFront[2];
            pKey->fFov          = camera.fFov;
            pKey->fHoldDuration = 0.0f;

            g_splineEditor.iSelectedWaypointIndex = g_splineEditor.workingSpline.iKeyframeCount;
            g_splineEditor.workingSpline.iKeyframeCount++;
        }
    }

    // Step FIFO playback queue; restore camera when all checked splines finish
    BOOL bWasPlaying = g_splineEditor.queuePlayer.bIsPlaying;
    vSplinePlayerStep(&g_splineEditor.queuePlayer, &camera, io.DeltaTime);
    if (bWasPlaying == TRUE && g_splineEditor.queuePlayer.bIsPlaying == FALSE)
    {
        vRestoreCameraAfterPreview(&g_splineEditor, &camera);
    }

    vRenderSplineScreenOverlay(&g_splineEditor);

    ImGui::Render();
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}

extern "C" void IMGUI_UNINIT(void)
{
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}