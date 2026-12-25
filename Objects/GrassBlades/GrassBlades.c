#include "../00-include/PSGE_OBJHEADERS.h"
#include <windows.h>
#include <GL/gl.h>
#include <math.h>
#include "..\ImGUI\imgui.h"

// Grid and wind settings editable at runtime via ImGui
static int   gGrassGridWidth   = 10;
static int   gGrassGridHeight  = 10;
static float gGrassGridSpacing = 0.25f;
static float gGrassSwayAmount  = 0.30f;
static float gGrassWindSpeed   = 3.00f;

// Global instance with default grass blade properties
GrassBlade blade =
{
    1.00f,  /* height */
    0.14f,  /* maxWidth */
    0.00f,  /* bend */
    0.00f,  /* yaw */
    12,     /* slices */
    0.00f   /* windOffset */
};

// Simple deterministic pseudo-random value in [0, 1] per grid cell
static float bladeHash(int x, int z)
{
    unsigned int n = (unsigned int)(x * 374761393 + z * 668265263);
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float)((n ^ (n >> 16)) & 0xFFFFu) / 65535.0f;
}

// Standalone Dear ImGui editor window registered as ObjectPanelFunc
void getGrassInScene(void)
{
    // Open a separate ImGui control panel
    ImGui::Begin("Grass Grid Editor");

    // Indicate what is currently being edited
    ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "Editing: Grass Grid");

    // Grid dimension controls (int for counts, float for spacing)
    if (ImGui::CollapsingHeader("Grid Settings", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::SliderInt("Width",     &gGrassGridWidth,   1, 50);
        ImGui::SliderInt("Height",    &gGrassGridHeight,  1, 50);
        ImGui::SliderFloat("Spacing", &gGrassGridSpacing, 0.05f, 1.00f, "%.2f");
    }

    ImGui::Separator();

    // Wind animation float sliders
    if (ImGui::CollapsingHeader("Wind Settings", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::SliderFloat("Sway Amount", &gGrassSwayAmount, 0.00f, 1.00f, "%.2f");
        ImGui::SliderFloat("Wind Speed",  &gGrassWindSpeed,  0.00f, 10.00f, "%.2f");
    }

    ImGui::Separator();

    // Reset all grid and wind parameters back to defaults
    if (ImGui::Button("Reset Grass Defaults"))
    {
        gGrassGridWidth   = 10;
        gGrassGridHeight  = 10;
        gGrassGridSpacing = 0.25f;
        gGrassSwayAmount  = 0.30f;
        gGrassWindSpeed   = 1.0f * 3.00f;
    }

    // Close the separate ImGui control panel
    ImGui::End();
}

// Advances the global wind phase strictly from deltaTime
void updateGrassBlade(float* scale, float* translate, float* rotate, float deltaTime)
{
    (void)scale;
    (void)translate;
    (void)rotate;

    // Increment wave phase and wrap around 2*PI
    blade.windOffset += gGrassWindSpeed * deltaTime;
    while (blade.windOffset > 6.2831853f)
    {
        blade.windOffset -= 6.2831853f;
    }
}

// Renders a single grass blade (local offset only; ObjectTranslator owns outer transform)
void grassBlade(float* scale, float* translation, float* rotation, int isEditorRequired)
{
    (void)isEditorRequired;

    int i;
    float tStart = 0.12f;

    float tx = 0.0f, ty = 0.0f, tz = 0.0f;
    float rx = 0.0f, ry = 0.0f, rz = 0.0f;
    float sx = 1.0f, sy = 1.0f, sz = 1.0f;

    // Guard against uninitialized blade properties
    if (blade.slices <= 0)
    {
        blade.height     = 1.00f;
        blade.maxWidth   = 0.14f;
        blade.bend       = 0.00f;
        blade.yaw        = 0.00f;
        blade.slices     = 12;
        blade.windOffset = 0.00f;
    }

    // Read optional local transform pointers passed by grassGrid
    if (translation != 0) { tx = translation[0]; ty = translation[1]; tz = translation[2]; }
    if (rotation != 0)    { rx = rotation[0];    ry = rotation[1];    rz = rotation[2]; }
    if (scale != 0)       { sx = scale[0];       sy = scale[1];       sz = scale[2]; }

    // Apply local transform for this blade
    glPushMatrix();
    glTranslatef(tx, ty, tz);
    glRotatef(rz, 0.0f, 0.0f, 1.0f);
    glRotatef(ry + blade.yaw, 0.0f, 1.0f, 0.0f);
    glRotatef(rx, 1.0f, 0.0f, 0.0f);
    glScalef(sx, sy, sz);

    // Build blade geometry as a vertical triangle strip
    glBegin(GL_TRIANGLE_STRIP);
    for (i = 0; i <= blade.slices; ++i)
    {
        float u = (float)i / (float)blade.slices;
        float t = tStart + (1.0f - tStart) * u;

        // Calculate wave sway with root pinned at u = 0
        float wave = sinf(blade.windOffset - u * 1.5f) * gGrassSwayAmount * (u * u);

        float px = wave;
        float py = blade.height * u;
        float pz = blade.bend * (u * u);

        float inside = t * (1.0f - t);
        float halfW = (inside > 0.0f) ? (blade.maxWidth * sqrtf(inside)) : 0.0f;

        // 3-stop color lerp: Dark Green -> Light Green -> Pure Green
        float r, g, b;
        if (u < 0.5f)
        {
            float k = u * 2.0f;
            r = 0.02f + (0.45f - 0.02f) * k;
            g = 0.22f + (0.85f - 0.22f) * k;
            b = 0.02f + (0.20f - 0.02f) * k;
        }
        else
        {
            float k = (u - 0.5f) * 2.0f;
            r = 0.45f + (0.00f - 0.45f) * k;
            g = 0.85f + (1.00f - 0.85f) * k;
            b = 0.20f + (0.00f - 0.20f) * k;
        }

        glColor3f(r, g, b);
        glNormal3f(0.0f, 0.0f, 1.0f);

        glVertex3f(px - halfW, py, pz);
        glVertex3f(px + halfW, py, pz);
    }
    glEnd();

    // Restore matrix stack
    glPopMatrix();
}

// Updates the wind animation for the entire grass grid
void updateGrassGrid(float* scale, float* translate, float* rotate, float deltaTime)
{
    updateGrassBlade(scale, translate, rotate, deltaTime);
}

// Renders a grid of grass blades with individual wind phase offsets
void grassGrid(float* scale, float* translate, float* rotate, int isEditorRequired)
{
    (void)scale;
    (void)translate;
    (void)rotate;
    (void)isEditorRequired;

    int x, z;
    float basePhase = blade.windOffset;

    // Center the grid around the object's local origin
    float startX = -((gGrassGridWidth - 1) * gGrassGridSpacing) * 0.5f;
    float startZ = -((gGrassGridHeight - 1) * gGrassGridSpacing) * 0.5f;

    // Loop over each grid cell and draw one blade with varied wind phase and yaw
    for (z = 0; z < gGrassGridHeight; ++z)
    {
        for (x = 0; x < gGrassGridWidth; ++x)
        {
            float h = bladeHash(x, z);

            float bladePos[3] = {
                startX + x * gGrassGridSpacing,
                0.0f,
                startZ + z * gGrassGridSpacing
            };

            // Slight random yaw so blades do not face the exact same plane
            float bladeRot[3] = { 0.0f, (h - 0.5f) * 60.0f, 0.0f };

            // Traveling wind wave across X/Z plus per-blade phase offset
            float windWaveOffset = (bladePos[0] * 1.3f) + (bladePos[2] * 0.9f) + (h * 6.2831853f);
            blade.windOffset = basePhase + windWaveOffset;

            grassBlade(0, bladePos, bladeRot, 0);
        }
    }

    // Restore original global phase after drawing the grid
    blade.windOffset = basePhase;
}