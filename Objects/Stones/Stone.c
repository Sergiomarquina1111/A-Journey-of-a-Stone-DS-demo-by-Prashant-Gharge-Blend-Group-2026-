// header files
#include <windows.h>
#include <stdio.h>   // For File i/o
#include <stdlib.h>  // For "exit()" function
#include <string.h>  // For strcpy, strlen, memcpy, memset
#include <math.h>

#define PI  3.14159265358979323846   // pi

// OpenGL related Header Files
#include <gl/GL.h>
#include <gl/GLU.h>

#include "../00-include/PSGE_OBJHEADERS.h"

static float gStoneTime = 0.0f;

static void setBumpColor(double bump)
{
    double t = fabs(bump) / 0.04;   // 0 = no bump, 1 = maximum bump
    if (t > 1.0) 
    {
        t = 1.0;
    }

    float g = 0.5f * (1.0f - (float)t);  // 0.5 (gray) down to 0.0 (black)
    glColor3f(g, g, g);
}

// Hash Function for random number generation based on integer coordinates, used for procedural noise
static float hash3(int x, int y, int z)
{
    // Multiply x,y,z by large primes, combine, and hash to [0,1]
    unsigned int n = (unsigned int)x * 374761393u + (unsigned int)y * 668265263u  + (unsigned int)z * 2147483647u;
    
    //  Shift and multiply to further scramble the bits
    n = (n ^ (n >> 13)) * 1274126177u;
    
    // Final scramble and map to [0,1]
    return (float)((n ^ (n >> 16)) & 0xFFFF) / 65535.0f;
}

// Linear interpolation between two values
#define LERP(a, b, t) ((a) + (t) * ((b) - (a)))

static float valueNoise(float x, float y, float z)
{
    int xi = (int)floorf(x), yi = (int)floorf(y), zi = (int)floorf(z);
    
    float u = x - xi, v = y - yi, w = z - zi;
    u = u * u * (3.0f - 2.0f * u);   // smooth fade curve
    v = v * v * (3.0f - 2.0f * v);
    w = w * w * (3.0f - 2.0f * w);

    float c[2][2][2];
    for (int dz = 0; dz < 2; dz++)
        for (int dy = 0; dy < 2; dy++)
            for (int dx = 0; dx < 2; dx++)
                c[dz][dy][dx] = hash3(xi + dx, yi + dy, zi + dz);

    float x0 = LERP(LERP(c[0][0][0], c[0][0][1], u), LERP(c[0][1][0], c[0][1][1], u), v);
    float x1 = LERP(LERP(c[1][0][0], c[1][0][1], u), LERP(c[1][1][0], c[1][1][1], u), v);

    return LERP(x0, x1, w);
}

static float fbm(float x, float y, float z)
{
    float sum = 0.0f, amp = 0.5f, freq = 1.0f;
    for (int k = 0; k < 4; k++)
    {
        sum  += amp * valueNoise(x * freq, y * freq, z * freq);
        freq *= 2.0f;
        amp  *= 0.5f;
    }
    return sum;   // roughly 0 to 1
}

void drawSphere(float radius , float *translation, float* scale)
{
	double R = radius; // Radius of the sphere

	int steps_theta = 180; // Longitude steps (0 to 360)
	int steps_phi = 360;   // Latitude steps (0 to 180)

    glPushMatrix();
    glTranslatef(translation[0], translation[1], translation[2]);
    glScalef(scale[0], scale[1], scale[2]);

	// Loop through each latitude band (phi slice)
	for (int j = 0; j < steps_phi; j++) 
	{
		double phi1  = ((double)j / steps_phi) * PI;
		double phi2  = ((double)(j + 1) / steps_phi) * PI;

		glBegin(GL_QUAD_STRIP);

		for (int i = 0; i <= steps_theta; i++) 
		{
			double theta = ((double)i / steps_theta) * (2.0 * PI);

            // --- Upper vertex of the strip (phi1) ---
            double nx1 = sin(phi1) * cos(theta);
            double ny1 = sin(phi1) * sin(theta);
            double nz1 = cos(phi1);

            double bump1 = 0.05 * (fbm(nx1 * 3.0f, ny1 * 3.0f, nz1 * 3.0f) * 2.0 - 1.0);
            double r1 = R + bump1;

            double x1 = r1 * nx1;
            double y1 = r1 * ny1;
            double z1 = r1 * nz1;

            setBumpColor(bump1);          // color for this vertex
            glVertex3f(x1, y1, z1);

            // --- Lower vertex of the strip (phi2) ---
            double nx2 = sin(phi2) * cos(theta);
            double ny2 = sin(phi2) * sin(theta);
            double nz2 = cos(phi2);

            double bump2 = 0.05 * (fbm(nx2 * 3.0f, ny2 * 3.0f, nz2 * 3.0f) * 2.0 - 1.0);
            double r2 = R + bump2;

            double x2 = r2 * nx2;
            double y2 = r2 * ny2;
            double z2 = r2 * nz2;

            setBumpColor(bump2);          // color for this vertex
            glVertex3f(x2, y2, z2);
		}

		glEnd();
	}

    glPopMatrix();

}

void drawEmoStone(float* translation, float* scale, float* rotation, float time, int animationState, int emotionState, float* eyeBlink, float* eyeLook)
{
  //draw body
  drawSphere(2.0f, translation, scale);

}

// Main Function to be called from the main program to draw the EmoStone character
void BringMeStone(float* translation, float* scale, float* rotation, float time, int animationState, int emotionState, float* eyeBlink, float* eyeLook)
{

    // Call the function to draw the EmoStone character with the provided parameters
    drawEmoStone(translation, scale, rotation, time, animationState, emotionState, eyeBlink, eyeLook);
}

void drawStone(float* scale, float* translate, float* rotate, int isEditorRequired)
{
    // Default values for the remaining BringMeStone parameters
    float defaultTime = 0.0f;
    int defaultAnimationState = 0;
    int defaultEmotionState = 0;
    float defaultEyeBlink[2] = { 0.0f, 0.0f };
    float defaultEyeLook[2] = { 0.0f, 0.0f };

    // Optional: Handle editor-specific behavior if needed
    if (isEditorRequired)
    {
        // Editor logic (e.g., gizmos, selection highlights) can go here
    }

    // Call BringMeStone (note the parameter order: translation, scale, rotation)
     BringMeStone(translate, scale, rotate, gStoneTime, defaultAnimationState, defaultEmotionState, defaultEyeBlink, defaultEyeLook);
}

void updateStone(float* scale, float* translate, float* rotate, float deltaTime)
{
    (void)scale;
    (void)translate;
    (void)rotate;

    gStoneTime += deltaTime;
}

