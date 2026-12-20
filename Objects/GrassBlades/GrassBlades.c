#include "../00-include/PSGE_OBJHEADERS.h"
#include <windows.h>
#include <GL/gl.h>
#include <math.h>

/* Global instance with default properties */
GrassBlade blade = 
{
    1.00f,  /* height */
    0.14f,  /* maxWidth */
    0.00f,  /* bend (0 so it stays flat in XY for pure left-right wave) */
    0.00f,  /* yaw */
    12,     /* slices (higher slices = smoother left-right curve) */
    0.00f   /* windOffset (stores current wave phase in radians) */
};

void updateGrassBlade(void)
{
    static DWORD lastTick = 0;
    DWORD currentTick = GetTickCount();
    float dt;

    if (lastTick == 0)
    {
        lastTick = currentTick;
    }

    dt = (float)(currentTick - lastTick) * 0.001f;
    lastTick = currentTick;

    /* Wave speed in radians per second (3.0f = ~1 full left-right cycle every 2 sec) */
    blade.windOffset += 3.0f * dt;
    if (blade.windOffset > 6.2831853f)
    {
        blade.windOffset -= 6.2831853f;
    }
}

void grassBlade(float *translation, float *rotation, float *scale) 
{
    int i;
    float tStart = 0.12f;
    float maxSway = 0.30f; /* Maximum left/right reach */

    float tx = 0.0f, ty = 0.0f, tz = 0.0f;
    float rx = 0.0f, ry = 0.0f, rz = 0.0f;
    float sx = 1.0f, sy = 1.0f, sz = 1.0f;

    if (blade.slices <= 0) {
        blade.height     = 1.00f;
        blade.maxWidth   = 0.14f;
        blade.bend       = 0.00f;
        blade.yaw        = 0.00f;
        blade.slices     = 12;
        blade.windOffset = 0.00f;
    }

    if (translation != 0) {
        tx = translation[0];
        ty = translation[1];
        tz = translation[2];
    }
    if (rotation != 0) {
        rx = rotation[0];
        ry = rotation[1];
        rz = rotation[2];
    }
    if (scale != 0) {
        sx = scale[0];
        sy = scale[1];
        sz = scale[2];
    }

    glPushMatrix();
    glTranslatef(tx, ty, tz);
    glRotatef(rz, 0.0f, 0.0f, 1.0f);
    glRotatef(ry + blade.yaw, 0.0f, 1.0f, 0.0f);
    glRotatef(rx, 1.0f, 0.0f, 0.0f);
    glScalef(sx, sy, sz);

    glBegin(GL_TRIANGLE_STRIP);
    for (i = 0; i <= blade.slices; ++i) {
        float u = (float)i / (float)blade.slices;
        float t = tStart + (1.0f - tStart) * u;

        /* Left-to-right traveling wave along X; root stays pinned at u = 0 */
        float wave = sinf(blade.windOffset - u * 1.5f) * maxSway * (u * u);

        float px = wave;
        float py = blade.height * u;
        float pz = blade.bend * (u * u);

        float inside = t * (1.0f - t);
        float halfW = (inside > 0.0f) ? (blade.maxWidth * sqrtf(inside)) : 0.0f;

        /* 3-stop color lerp: Dark Green -> Light Green -> Pure Green */
        float r, g, b;
        if (u < 0.5f) {
            float k = u * 2.0f;
            r = 0.02f + (0.45f - 0.02f) * k;
            g = 0.22f + (0.85f - 0.22f) * k;
            b = 0.02f + (0.20f - 0.02f) * k;
        } else {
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

    glPopMatrix();
}