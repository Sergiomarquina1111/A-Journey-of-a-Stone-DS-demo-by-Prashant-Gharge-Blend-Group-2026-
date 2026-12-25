// Shree Ganeshay namha

/*
    Different types of trees
    1. F-[[X]+X]+F[+FX]-X with depth = 6 only;
    2. FFX[+X][-X]  with depth 4-5
   *3. F[+X+X][-X-X] with depth 4 to 6
    4. F+[[X]-X]-F[-FX]+X with depth 6 or less
*/

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <gl/GL.h>
#include <gl/GLU.h>

#include "../ImGUI/imgui.h"
#include "../ImGUI/imgui_impl_win32.h"
#include "../ImGUI/imgui_impl_opengl2.h"
#include "../00-include/PSGE_OBJHEADERS.h"

#define PI 3.14159265358979323846f

// ============================================================
// Global Editable Tree State (declared extern in PSGE_OBJHEADERS.h)
// ============================================================
TreeMesh       gMesh;
SplineRuleNode gSplineNodes[MAX_SPLINE_NODES];
int            gSplineNodeCount   = 0;

int            gTreeIs3D          = 0;
int            gTreeStepsPerSpan  = 4;
float          gTreeBaseStep      = 0.18f;
float          gTreeLeafSize      = 0.12f;
int            gTreeLeafMinDepth  = 1;
float          gTreeTime          = 0.0f;
int            gTreeNeedsRebuild  = 1;

// Transform (Gizmo) & Editor Error Buffer
static float gTreeTranslate[3] = { 0.0f, -2.0f, -10.0f };
static float gTreeRotation[3]  = { 0.0f,  0.0f,   0.0f };
static float gTreeScale[3]     = { 1.0f,  1.0f,   1.0f };
static char  gTreeErrorMsg[256] = "";

// leafs
static float leaf_red   = 0.12f;
static float leaf_green = 0.65f;
static float leaf_blue  = 0.12f;

// ============================================================
// Vector Math Helpers
// ============================================================
static float vec3Len(const float v[3])
{
    return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

static void vec3Normalize(float v[3])
{
    float len = vec3Len(v);
    if (len > 1e-6f)
    {
        v[0] /= len;
        v[1] /= len;
        v[2] /= len;
    }
}

static float vec3Dot(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void vec3Cross(const float a[3], const float b[3], float out[3])
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static void vec3Rotate(const float v[3], const float axis[3], float deg, float out[3])
{
    float rad = deg * (PI / 180.0f);
    float c   = cosf(rad);
    float s   = sinf(rad);

    float dot = vec3Dot(axis, v);
    float cross[3];
    vec3Cross(axis, v, cross);

    for (int i = 0; i < 3; i++)
        out[i] = v[i] * c + cross[i] * s + axis[i] * dot * (1.0f - c);
}

// ============================================================
// Catmull-Rom Spline Evaluator & Frame Builder
// ============================================================
static void evalCatmullRom(const float p0[3], const float p1[3],
                           const float p2[3], const float p3[3],
                           float t, float outPos[3], float outTangent[3])
{
    float t2 = t * t;
    float t3 = t2 * t;

    for (int i = 0; i < 3; i++)
    {
        outPos[i] = 0.5f * (
            (2.0f * p1[i]) +
            (-p0[i] + p2[i]) * t +
            (2.0f * p0[i] - 5.0f * p1[i] + 4.0f * p2[i] - p3[i]) * t2 +
            (-p0[i] + 3.0f * p1[i] - 3.0f * p2[i] + p3[i]) * t3
        );

        outTangent[i] = 0.5f * (
            (-p0[i] + p2[i]) +
            2.0f * (2.0f * p0[i] - 5.0f * p1[i] + 4.0f * p2[i] - p3[i]) * t +
            3.0f * (-p0[i] + 3.0f * p1[i] - 3.0f * p2[i] + p3[i]) * t2
        );
    }

    vec3Normalize(outTangent);
}

static void buildFrameFromTangent(const float tangent[3],
                                  const float prevU[3],
                                  AntTracer *st)
{
    st->HeaderVector[0] = tangent[0];
    st->HeaderVector[1] = tangent[1];
    st->HeaderVector[2] = tangent[2];
    vec3Normalize(st->HeaderVector);

    float refU[3] = { prevU[0], prevU[1], prevU[2] };

    float alignment = fabsf(vec3Dot(st->HeaderVector, refU));
    if (alignment > 0.99f)
    {
        refU[0] = 1.0f; refU[1] = 0.0f; refU[2] = 0.0f;
        if (fabsf(vec3Dot(st->HeaderVector, refU)) > 0.99f)
        {
            refU[0] = 0.0f; refU[1] = 0.0f; refU[2] = 1.0f;
        }
    }

    vec3Cross(refU, st->HeaderVector, st->LeftVector);
    vec3Normalize(st->LeftVector);

    vec3Cross(st->HeaderVector, st->LeftVector, st->UpVector);
    vec3Normalize(st->UpVector);
}

// ============================================================
// L-System String Expander & Validator
// ============================================================
static char *dupString(const char *src)
{
    size_t len = strlen(src);
    char *copy = (char *)malloc(len + 1);
    if (copy == NULL)
        exit(1);

    memcpy(copy, src, len + 1);
    return copy;
}

static char *expandNodeRule(const char *axiom, const char *xReplacement, int depth)
{
    char *current = dupString(axiom);
    size_t currentLen = strlen(current);
    size_t repLen = strlen(xReplacement);

    for (int g = 0; g < depth; g++)
    {
        size_t nextLen = 0;
        for (size_t i = 0; i < currentLen; i++)
        {
            if (current[i] == 'X')
                nextLen += repLen;
            else if (current[i] == 'F')
                nextLen += 2;
            else
                nextLen += 1;
        }

        char *next = (char *)malloc(nextLen + 1);
        if (next == NULL)
            exit(1);

        size_t w = 0;
        for (size_t i = 0; i < currentLen; i++)
        {
            if (current[i] == 'X')
            {
                memcpy(next + w, xReplacement, repLen);
                w += repLen;
            }
            else if (current[i] == 'F')
            {
                next[w++] = 'F';
                next[w++] = 'F';
            }
            else
            {
                next[w++] = current[i];
            }
        }
        next[w] = '\0';

        free(current);
        current = next;
        currentLen = nextLen;
    }

    return current;
}

int validateRuleString(const char *replacement, int depth, int is3D,
                       float yaw, float pitch, float roll,
                       char *outErr, size_t errSize)
{
    if (replacement == NULL || replacement[0] == '\0')
    {
        snprintf(outErr, errSize, "Error: Replacement string cannot be empty.");
        return 0;
    }

    if (depth < 1 || depth > 6)
    {
        snprintf(outErr, errSize, "Error: Depth must be between 1 and 6.");
        return 0;
    }

    int bracketBalance = 0;
    int hasYaw = 0, hasPitch = 0, hasRoll = 0;

    for (size_t i = 0; replacement[i] != '\0'; i++)
    {
        char c = replacement[i];

        if (c == '[') bracketBalance++;
        else if (c == ']') bracketBalance--;

        if (bracketBalance < 0)
        {
            snprintf(outErr, errSize, "Error: Unmatched ']' in replacement string.");
            return 0;
        }

        if (c == '+' || c == '-') hasYaw = 1;
        if (c == '&' || c == '^') hasPitch = 1;
        if (c == '/' || c == '\\') hasRoll = 1;
    }

    if (bracketBalance != 0)
    {
        snprintf(outErr, errSize, "Error: Unclosed '[' bracket in replacement string.");
        return 0;
    }

    if (is3D)
    {
        if (!hasYaw || (!hasPitch && !hasRoll))
        {
            snprintf(outErr, errSize,
                     "3D Error: Rule needs Yaw (+/-) and Pitch (&/^) or Roll (/\\).");
            return 0;
        }

        if (fabsf(yaw) < 0.01f ||
            (hasPitch && fabsf(pitch) < 0.01f) ||
            (hasRoll  && fabsf(roll)  < 0.01f))
        {
            snprintf(outErr, errSize,
                     "3D Error: Active Yaw/Pitch/Roll angles must be non-zero.");
            return 0;
        }
    }

    outErr[0] = '\0';
    return 1;
}

// ============================================================
// Mesh Buffer Helpers
// ============================================================
static void pushSegment(TreeMesh *m, Segment s)
{
    if (m->segCount == m->segCap)
    {
        m->segCap = (m->segCap == 0) ? 4096 : m->segCap * 2;
        Segment *p = (Segment *)realloc(m->segs, (size_t)m->segCap * sizeof(Segment));
        if (p == NULL)
            exit(1);
        m->segs = p;
    }

    m->segs[m->segCount++] = s;

    if (s.y2 > m->maxY) m->maxY = s.y2;
    float pEnd[3] = { s.x2, s.y2, s.z2 };
    float ext = vec3Len(pEnd);
    if (ext > m->maxExtent) m->maxExtent = ext;
}

static void pushLeaf(TreeMesh *m, Leaf lf)
{
    if (m->leafCount == m->leafCap)
    {
        m->leafCap = (m->leafCap == 0) ? 1024 : m->leafCap * 2;
        Leaf *p = (Leaf *)realloc(m->leaves, (size_t)m->leafCap * sizeof(Leaf));
        if (p == NULL)
            exit(1);
        m->leaves = p;
    }

    m->leaves[m->leafCount++] = lf;

    for (int k = 0; k < 6; k++)
    {
        if (lf.base[1] + lf.size > m->maxY) 
            m->maxY = lf.base[1] + lf.size;
        
        float ext = vec3Len(lf.base) + lf.size;
        
        if (ext > m->maxExtent) 
            m->maxExtent = ext;
    }
}

static float segmentHalfWidth(float y, int depth)
{
    if (depth == 0)
    {
        float baseWidth   = 0.16f;
        float minWidth    = 0.03f;
        float heightTaper = expf(-y * 0.25f);
        float w = baseWidth * heightTaper;
        return (w < minWidth) ? minWidth : w;
    }
    else
    {
        float baseWidth   = 0.085f;
        float minWidth    = 0.008f;
        float depthTaper  = powf(0.76f, (float)depth);
        float heightTaper = expf(-y * 0.08f);
        float w = baseWidth * depthTaper * heightTaper;
        return (w < minWidth) ? minWidth : w;
    }
}

static Leaf makeLeaf(const AntTracer *st, int depth, float leafSz)
{
    Leaf lf;
    lf.base[0] = st->x; lf.base[1] = st->y; lf.base[2] = st->z;
    memcpy(lf.H, st->HeaderVector, sizeof(lf.H));
    memcpy(lf.L, st->LeftVector,   sizeof(lf.L));
    memcpy(lf.U, st->UpVector,     sizeof(lf.U));
    lf.size  = leafSz;
    lf.shade = 0.4f + depth * 0.04f;
    
    if (lf.shade > 0.9f) 
        lf.shade = 0.9f;
    
    return lf;
}

// ============================================================
// Branch Emitter & Hybrid Tree Builder
// ============================================================
static void emitBranchFromRule(TreeMesh *m,
                               const AntTracer *startState,
                               const char *str,
                               float yaw, float pitch, float roll,
                               float step, float leafSz,
                               int baseDepth, int leafMinDepth)
{
    AntTracer st = *startState;
    AntTracer stack[MAX_TREE_DEPTH];
    int sp = 0;
    float tmp[3];

    for (size_t i = 0; str[i] != '\0'; i++)
    {
        switch (str[i])
        {
        case 'F':
        {
            float nx = st.x + step * st.HeaderVector[0];
            float ny = st.y + step * st.HeaderVector[1];
            float nz = st.z + step * st.HeaderVector[2];

            Segment sg;
            sg.x1 = st.x; sg.y1 = st.y; sg.z1 = st.z;
            sg.x2 = nx;   sg.y2 = ny;   sg.z2 = nz;

            memcpy(sg.L, st.LeftVector, sizeof(sg.L));
            memcpy(sg.U, st.UpVector,   sizeof(sg.U));

            int effectiveDepth = baseDepth + sp;
            sg.w1 = segmentHalfWidth(st.y, effectiveDepth);
            sg.w2 = segmentHalfWidth(ny,   effectiveDepth);

            // Smooth collar where a branch attaches to the trunk
            if (sp == 0 && baseDepth > 0)
            {
                float trunkW = segmentHalfWidth(st.y, 0);
                sg.w1 = trunkW * 0.72f; // Flare base into the trunk
            }

            sg.depth = effectiveDepth;

            pushSegment(m, sg);

            st.x = nx;
            st.y = ny;
            st.z = nz;
            break;
        }

        case '+':
            vec3Rotate(st.HeaderVector, st.UpVector,  yaw, tmp); memcpy(st.HeaderVector, tmp, sizeof(tmp));
            vec3Rotate(st.LeftVector,   st.UpVector,  yaw, tmp); memcpy(st.LeftVector,   tmp, sizeof(tmp));
            break;

        case '-':
            vec3Rotate(st.HeaderVector, st.UpVector, -yaw, tmp); memcpy(st.HeaderVector, tmp, sizeof(tmp));
            vec3Rotate(st.LeftVector,   st.UpVector, -yaw, tmp); memcpy(st.LeftVector,   tmp, sizeof(tmp));
            break;

        case '&':
            vec3Rotate(st.HeaderVector, st.LeftVector,  pitch, tmp); memcpy(st.HeaderVector, tmp, sizeof(tmp));
            vec3Rotate(st.UpVector,     st.LeftVector,  pitch, tmp); memcpy(st.UpVector,     tmp, sizeof(tmp));
            break;

        case '^':
            vec3Rotate(st.HeaderVector, st.LeftVector, -pitch, tmp); memcpy(st.HeaderVector, tmp, sizeof(tmp));
            vec3Rotate(st.UpVector,     st.LeftVector, -pitch, tmp); memcpy(st.UpVector,     tmp, sizeof(tmp));
            break;

        case '/':
            vec3Rotate(st.LeftVector, st.HeaderVector,  roll, tmp); memcpy(st.LeftVector, tmp, sizeof(tmp));
            vec3Rotate(st.UpVector,   st.HeaderVector,  roll, tmp); memcpy(st.UpVector,   tmp, sizeof(tmp));
            break;

        case '\\':
            vec3Rotate(st.LeftVector, st.HeaderVector, -roll, tmp); memcpy(st.LeftVector, tmp, sizeof(tmp));
            vec3Rotate(st.UpVector,   st.HeaderVector, -roll, tmp); memcpy(st.UpVector,   tmp, sizeof(tmp));
            break;

        case '[':
            if (sp < MAX_TREE_DEPTH - 1)
                stack[sp++] = st;
            break;

        case ']':
            if (sp > 0)
            {
                if (sp > leafMinDepth)
                {
                    Leaf lf = makeLeaf(&st, baseDepth + sp, leafSz);
                    pushLeaf(m, lf);
                }
                sp--;
                st = stack[sp];
            }
            break;

        default:
            break;
        }
    }
}

static int clampIndex(int idx, int count)
{
    if (idx < 0) return 0;
    if (idx >= count) return count - 1;
    return idx;
}

TreeMesh buildSplineTreeMesh(const SplineRuleNode *nodes, int nodeCount, int stepsPerSpan, float baseStep, float leafSz, int is3D, int leafMinDepth)
{
    TreeMesh m;
    memset(&m, 0, sizeof(m));

    if (nodes == NULL || nodeCount < 2)
        return m;

    if (stepsPerSpan < 1)
        stepsPerSpan = 1;

    const char *activeRep   = nodes[0].replacement;
    int         activeDepth = nodes[0].localDepth;
    float       activeYaw   = nodes[0].yaw;
    float       activePitch = nodes[0].pitch;
    float       activeRoll  = nodes[0].roll;
    float       activeScale = (nodes[0].stepScale > 0.01f) ? nodes[0].stepScale : 1.0f;

    float prevU[3] = { 0.0f, 0.0f, 1.0f };

    for (int i = 0; i < nodeCount - 1; i++)
    {
        if (nodes[i].useCustomRule)
        {
            activeRep   = nodes[i].replacement;
            activeDepth = nodes[i].localDepth;
            activeYaw   = nodes[i].yaw;
            activePitch = nodes[i].pitch;
            activeRoll  = nodes[i].roll;
            activeScale = (nodes[i].stepScale > 0.01f) ? nodes[i].stepScale : 1.0f;
        }

        const float *p0 = nodes[clampIndex(i - 1, nodeCount)].pos;
        const float *p1 = nodes[clampIndex(i,     nodeCount)].pos;
        const float *p2 = nodes[clampIndex(i + 1, nodeCount)].pos;
        const float *p3 = nodes[clampIndex(i + 2, nodeCount)].pos;

        float prevPos[3], prevTan[3];
        evalCatmullRom(p0, p1, p2, p3, 0.0f, prevPos, prevTan);

        AntTracer st;
        memset(&st, 0, sizeof(st));
        st.x = prevPos[0]; st.y = prevPos[1]; st.z = prevPos[2];
        buildFrameFromTangent(prevTan, prevU, &st);
        memcpy(prevU, st.UpVector, sizeof(prevU));

        if (activeRep != NULL && activeRep[0] != '\0' && activeDepth > 0)
        {
            float pitch = is3D ? activePitch : 0.0f;
            float roll  = is3D ? activeRoll  : 0.0f;
            float step  = baseStep * activeScale;

            char *expanded = expandNodeRule("X", activeRep, activeDepth);
            emitBranchFromRule(&m, &st, expanded,
                               activeYaw, pitch, roll,
                               step, leafSz, i, leafMinDepth);
            free(expanded);
        }

        for (int s = 1; s <= stepsPerSpan; s++)
        {
            float t = (float)s / (float)stepsPerSpan;
            float curPos[3], curTan[3];
            evalCatmullRom(p0, p1, p2, p3, t, curPos, curTan);

            buildFrameFromTangent(curTan, prevU, &st);
            memcpy(prevU, st.UpVector, sizeof(prevU));

            Segment sg;
            sg.x1 = prevPos[0]; sg.y1 = prevPos[1]; sg.z1 = prevPos[2];
            sg.x2 = curPos[0];  sg.y2 = curPos[1];  sg.z2 = curPos[2];
            memcpy(sg.L, st.LeftVector, sizeof(sg.L));
            memcpy(sg.U, st.UpVector,   sizeof(sg.U));
            sg.w1    = segmentHalfWidth(prevPos[1], 0);
            sg.w2    = segmentHalfWidth(curPos[1],  0);
            sg.depth = 0;

            pushSegment(&m, sg);

            memcpy(prevPos, curPos, sizeof(prevPos));
        }
    }

    return m;
}

// ============================================================
// Wind Sway & OpenGL Renderer
// ============================================================
static void swayPoint(float x, float y, float z, float invH,
                      float time, float phase, float *ox, float *oz)
{
    float b = y * invH;
    if (b < 0.0f) b = 0.0f;
    if (b > 1.0f) b = 1.0f;

    float bb   = b * b;
    float wave = sinf(time * TREE_SWAY_SPEED + phase);

    *ox = x + TREE_SWAY_X * bb * wave;
    *oz = z;
}

#define BARK_SIDES 6 // 6 = fast hexagonal tube, 8 = smoother round tube

static void drawTaperedTube(const Segment *sg, float invH, float time, float phase, float plankWidth)
{
    float x1, z1, x2, z2;
    swayPoint(sg->x1, sg->y1, sg->z1, invH, time, phase, &x1, &z1);
    swayPoint(sg->x2, sg->y2, sg->z2, invH, time, phase, &x2, &z2);
    float y1 = sg->y1, y2 = sg->y2;

    float r1 = sg->w1 * plankWidth;
    float r2 = sg->w2 * plankWidth;

    // Slight bark darkening at the bottom, warmer brown higher up
    float shade1 = 0.55f + 0.45f * (y1 * invH);
    float shade2 = 0.55f + 0.45f * (y2 * invH);

    for (int s = 0; s < BARK_SIDES; s++)
    {
        float a0 = (2.0f * PI * (float)s) / (float)BARK_SIDES;
        float a1 = (2.0f * PI * (float)(s + 1)) / (float)BARK_SIDES;

        float c0 = cosf(a0), s0 = sinf(a0);
        float c1 = cosf(a1), s1 = sinf(a1);

        // Ring offset directions around the segment's L / U frame
        float d0[3] = { sg->L[0] * c0 + sg->U[0] * s0, sg->L[1] * c0 + sg->U[1] * s0, sg->L[2] * c0 + sg->U[2] * s0 };
        float d1[3] = { sg->L[0] * c1 + sg->U[0] * s1, sg->L[1] * c1 + sg->U[1] * s1, sg->L[2] * c1 + sg->U[2] * s1 };

        // Subtle side-to-side lighting fake so the tube looks round even without GL_LIGHTING
        float sideLight = 0.75f + 0.25f * c0;

        glColor3f(0.28f * shade1 * sideLight, 0.16f * shade1 * sideLight, 0.08f * shade1 * sideLight);
        glVertex3f(x1 + d0[0] * r1, y1 + d0[1] * r1, z1 + d0[2] * r1);
        glVertex3f(x1 + d1[0] * r1, y1 + d1[1] * r1, z1 + d1[2] * r1);

        glColor3f(0.28f * shade2 * sideLight, 0.16f * shade2 * sideLight, 0.08f * shade2 * sideLight);
        glVertex3f(x2 + d1[0] * r2, y2 + d1[1] * r2, z2 + d1[2] * r2);
        glVertex3f(x2 + d0[0] * r2, y2 + d0[1] * r2, z2 + d0[2] * r2);
    }
}

static void drawTreeMesh(const TreeMesh *m, float time, float phase, float plankWidth, const float leafColor[3])
{
    float invH = 1.0f / ((m->maxY > 1e-6f) ? m->maxY : 1e-6f);

    glBegin(GL_QUADS);
    
    for (int i = 0; i < m->segCount; i++)
    {
        drawTaperedTube(&m->segs[i], invH, time, phase, plankWidth);
    }

    glEnd();
    
    const int leafSegs = 4; // 4 slices = smooth teardrop/lanceolate leaf

    glBegin(GL_TRIANGLES);
    for (int i = 0; i < m->leafCount; i++)
    {
        const Leaf *lf = &m->leaves[i];
        float flutter = TREE_LEAF_FLUTTER * sinf(time * TREE_LEAF_FLUT_SPEED + i * 1.7f);
        float maxW = lf->size * 0.35f; // Half-width of leaf

        for (int s = 0; s < leafSegs; s++)
        {
            float t0 = (float)s / (float)leafSegs;
            float t1 = (float)(s + 1) / (float)leafSegs;

            // Width profile: narrow stem -> wide middle -> pointed tip
            float w0 = sinf(t0 * PI) * maxW;
            float w1 = sinf(t1 * PI) * maxW;

            // Arch/droop profile along the midrib
            float arch0 = sinf(t0 * PI) * lf->size * 0.14f - (t0 * t0) * lf->size * 0.12f;
            float arch1 = sinf(t1 * PI) * lf->size * 0.14f - (t1 * t1) * lf->size * 0.12f;

            float c0[3], c1[3];
            for (int k = 0; k < 3; k++)
            {
                c0[k] = lf->base[k] + lf->H[k] * (t0 * lf->size) + lf->U[k] * arch0;
                c1[k] = lf->base[k] + lf->H[k] * (t1 * lf->size) + lf->U[k] * arch1;
            }

            float ox0, oz0, ox1, oz1;
            swayPoint(c0[0], c0[1], c0[2], invH, time, phase, &ox0, &oz0);
            swayPoint(c1[0], c1[1], c1[2], invH, time, phase, &ox1, &oz1);
            ox0 += flutter * t0;
            ox1 += flutter * t1;

            // Center midrib slightly darker green, edges brighter green
            float shade0 = lf->shade * 0.55f + 0.15f * t0;
            float shade1 = lf->shade * 0.85f + 0.25f * t1;

            float r0 = leafColor[0] * shade0;
            float g0 = leafColor[1] * shade0;
            float b0 = leafColor[2] * shade0;

            float r1 = leafColor[0] * shade1;
            float g1 = leafColor[1] * shade1;
            float b1 = leafColor[2] * shade1;

            // Left half of leaf slice
            float l0[3] = { ox0 - lf->L[0] * w0, c0[1] - lf->L[1] * w0, oz0 - lf->L[2] * w0 };
            float l1[3] = { ox1 - lf->L[0] * w1, c1[1] - lf->L[1] * w1, oz1 - lf->L[2] * w1 };
            float m0[3] = { ox0, c0[1], oz0 };
            float m1[3] = { ox1, c1[1], oz1 };

            glColor3f(r0, g0, b0); glVertex3fv(m0);
            glColor3f(r1, g1, b1); glVertex3fv(l0);
            glColor3f(r1, g1, b1); glVertex3fv(l1);

            glColor3f(r0, g0, b0); glVertex3fv(m0);
            glColor3f(r1, g1, b1); glVertex3fv(l1);
            glColor3f(r0, g0, b0); glVertex3fv(m1);

            // Right half of leaf slice
            float rt0[3] = { ox0 + lf->L[0] * w0, c0[1] + lf->L[1] * w0, oz0 + lf->L[2] * w0 };
            float rt1[3] = { ox1 + lf->L[0] * w1, c1[1] + lf->L[1] * w1, oz1 + lf->L[2] * w1 };

            glColor3f(r0, g0, b0); glVertex3fv(m0);
            glColor3f(r0, g0, b0); glVertex3fv(m1);
            glColor3f(r1, g1, b1); glVertex3fv(rt1);

            glColor3f(r0, g0, b0); glVertex3fv(m0);
            glColor3f(r1, g1, b1); glVertex3fv(rt1);
            glColor3f(r1, g1, b1); glVertex3fv(rt0);
        }

    }
    glEnd();
}

void freeSplineTree(void)
{
    free(gMesh.segs);
    free(gMesh.leaves);
    memset(&gMesh, 0, sizeof(gMesh));
}

static void ensureDefaultSplineNodes(void)
{
    if (gSplineNodeCount >= 2)
        return;

    gTreeIs3D         = 1;
    gTreeBaseStep     = 0.16f;
    gTreeLeafSize     = 0.18f;
    gTreeStepsPerSpan = 6;
    gSplineNodeCount  = 5;

    // P0: Lower wide boughs
    gSplineNodes[0].pos[0] = 0.0f; gSplineNodes[0].pos[1] = 0.0f; gSplineNodes[0].pos[2] = 0.0f;
    strcpy(gSplineNodes[0].replacement, "F[+X&X][-X^X]/F[+X\\X]");
    gSplineNodes[0].localDepth    = 4;
    gSplineNodes[0].yaw           = 38.0f;
    gSplineNodes[0].pitch         = 32.0f;
    gSplineNodes[0].roll          = 45.0f;
    gSplineNodes[0].stepScale     = 1.1f;
    gSplineNodes[0].useCustomRule = 1;

    // P1: Mid-lower layer
    gSplineNodes[1].pos[0] = 0.05f; gSplineNodes[1].pos[1] = 1.3f; gSplineNodes[1].pos[2] = 0.0f;
    strcpy(gSplineNodes[1].replacement, "F[+X&X][-X^X]\\F[-X/X]");
    gSplineNodes[1].localDepth    = 4;
    gSplineNodes[1].yaw           = 35.0f;
    gSplineNodes[1].pitch         = 30.0f;
    gSplineNodes[1].roll          = 50.0f;
    gSplineNodes[1].stepScale     = 0.85f;
    gSplineNodes[1].useCustomRule = 1;

    // P2: Mid-upper layer
    gSplineNodes[2].pos[0] = -0.04f; gSplineNodes[2].pos[1] = 2.6f; gSplineNodes[2].pos[2] = 0.0f;
    strcpy(gSplineNodes[2].replacement, "F[+X&X][-X^X]/F[+X\\X]");
    gSplineNodes[2].localDepth    = 3;
    gSplineNodes[2].yaw           = 30.0f;
    gSplineNodes[2].pitch         = 26.0f;
    gSplineNodes[2].roll          = 45.0f;
    gSplineNodes[2].stepScale     = 0.65f;
    gSplineNodes[2].useCustomRule = 1;

    // P3: Top spire
    gSplineNodes[3].pos[0] = 0.0f; gSplineNodes[3].pos[1] = 3.8f; gSplineNodes[3].pos[2] = 0.0f;
    strcpy(gSplineNodes[3].replacement, "F[+X&X][-X^X]");
    gSplineNodes[3].localDepth    = 3;
    gSplineNodes[3].yaw           = 22.0f;
    gSplineNodes[3].pitch         = 20.0f;
    gSplineNodes[3].roll          = 40.0f;
    gSplineNodes[3].stepScale     = 0.45f;
    gSplineNodes[3].useCustomRule = 1;

    // P4: Tip guide pin
    gSplineNodes[4].pos[0] = 0.0f; gSplineNodes[4].pos[1] = 4.6f; gSplineNodes[4].pos[2] = 0.0f;
    gSplineNodes[4].useCustomRule = 0;

    gTreeNeedsRebuild = 1;
}

void rebuildSplineTree(void)
{

    freeSplineTree();

    ensureDefaultSplineNodes(); //

    if (gSplineNodeCount < 2)
        return;

    gMesh = buildSplineTreeMesh(
        gSplineNodes,
        gSplineNodeCount,
        gTreeStepsPerSpan,
        gTreeBaseStep,
        gTreeLeafSize,
        gTreeIs3D,
        gTreeLeafMinDepth
    );

    gTreeNeedsRebuild = 0;
}

void drawTree(float *translate, float *scale, float *rotation, int isEditorRequired)
{
    (void)translate;
    (void)scale;
    (void)rotation;
    (void)isEditorRequired;

    // 1. Draw the live preview tree only when no spawned tree is selected
    if (gSelectedTreeIdx == -1)
    {
        if (gTreeNeedsRebuild || gMesh.segs == NULL)
            rebuildSplineTree();

        float previewColor[3] = { leaf_red, leaf_green, leaf_blue };
        drawTreeMesh(&gMesh, gTreeTime * 1.1f, 0.0f, 1.750f, previewColor);
    }

    // 2. Draw all spawned trees relative to Object 0's transform
    for (int i = 0; i < gSpawnedCount; i++)
    {
        TreeInstance *inst = &gSpawnedTrees[i];

        glPushMatrix();
        glTranslatef(inst->translate[0], inst->translate[1], inst->translate[2]);
        glRotatef(inst->rotation[0], 1.0f, 0.0f, 0.0f);
        glRotatef(inst->rotation[1], 0.0f, 1.0f, 0.0f);
        glRotatef(inst->rotation[2], 0.0f, 0.0f, 1.0f);
        glScalef(inst->scale[0], inst->scale[1], inst->scale[2]);

        drawTreeMesh(&inst->mesh, gTreeTime * 1.1f, inst->phase, 1.750f, inst->leafColor);
        glPopMatrix();
    }
}

void updateTree(float *scale, float *translate, float *rotate, float deltaTime)
{
    (void)scale;
    (void)translate;
    (void)rotate;

    gTreeTime += deltaTime;
}

// ============================================================
// ImGui Editor
// ============================================================


static void copyEditorToInstance(TreeInstance *inst)
{
    memcpy(inst->translate, gTreeTranslate, sizeof(inst->translate));
    memcpy(inst->rotation,  gTreeRotation,  sizeof(inst->rotation));
    memcpy(inst->scale,     gTreeScale,     sizeof(inst->scale));

    memcpy(inst->nodes, gSplineNodes, sizeof(gSplineNodes));
    inst->nodeCount    = gSplineNodeCount;
    inst->is3D         = gTreeIs3D;
    inst->stepsPerSpan = gTreeStepsPerSpan;
    inst->baseStep     = gTreeBaseStep;
    inst->leafSize     = gTreeLeafSize;
    inst->leafMinDepth = gTreeLeafMinDepth;
    inst->leafColor[0] = leaf_red;
    inst->leafColor[1] = leaf_green;
    inst->leafColor[2] = leaf_blue;
}

static void loadInstanceIntoEditor(int idx)
{
    if (idx < 0 || idx >= gSpawnedCount)
        return;

    TreeInstance *inst = &gSpawnedTrees[idx];
    memcpy(gTreeTranslate, inst->translate, sizeof(gTreeTranslate));
    memcpy(gTreeRotation,  inst->rotation,  sizeof(gTreeRotation));
    memcpy(gTreeScale,     inst->scale,     sizeof(gTreeScale));

    memcpy(gSplineNodes, inst->nodes, sizeof(gSplineNodes));
    gSplineNodeCount  = inst->nodeCount;
    gTreeIs3D         = inst->is3D;
    gTreeStepsPerSpan = inst->stepsPerSpan;
    gTreeBaseStep     = inst->baseStep;
    gTreeLeafSize     = inst->leafSize;
    gTreeLeafMinDepth = inst->leafMinDepth;

    gSelectedTreeIdx  = idx;
    gTreeNeedsRebuild = 1;

    leaf_red   = inst->leafColor[0];
    leaf_green = inst->leafColor[1];
    leaf_blue  = inst->leafColor[2];
}

static void rebuildInstanceMesh(TreeInstance *inst)
{
    free(inst->mesh.segs);
    free(inst->mesh.leaves);
    memset(&inst->mesh, 0, sizeof(TreeMesh));

    inst->mesh = buildSplineTreeMesh(
        inst->nodes, inst->nodeCount,
        inst->stepsPerSpan, inst->baseStep,
        inst->leafSize, inst->is3D, inst->leafMinDepth
    );
}

static void spawnCurrentTree(void)
{
    if (gSpawnedCount >= MAX_SPAWNED_TREES || gSplineNodeCount < 2)
        return;

    TreeInstance *inst = &gSpawnedTrees[gSpawnedCount];
    memset(inst, 0, sizeof(TreeInstance));
    copyEditorToInstance(inst);
    inst->phase = gSpawnedCount * 1.37f;
    rebuildInstanceMesh(inst);

    gSelectedTreeIdx = gSpawnedCount; // Auto-select newly spawned tree
    gSpawnedCount++;
}

static void saveSelectedTree(void)
{
    if (gSelectedTreeIdx < 0 || gSelectedTreeIdx >= gSpawnedCount)
        return;

    TreeInstance *inst = &gSpawnedTrees[gSelectedTreeIdx];
    copyEditorToInstance(inst);
    rebuildInstanceMesh(inst);
}

static void deleteSelectedTree(void)
{
    if (gSelectedTreeIdx < 0 || gSelectedTreeIdx >= gSpawnedCount)
        return;

    free(gSpawnedTrees[gSelectedTreeIdx].mesh.segs);
    free(gSpawnedTrees[gSelectedTreeIdx].mesh.leaves);

    for (int i = gSelectedTreeIdx; i < gSpawnedCount - 1; i++)
        gSpawnedTrees[i] = gSpawnedTrees[i + 1];

    gSpawnedCount--;
    gSelectedTreeIdx = -1;
}

static void clearSpawnedTrees(void)
{
    for (int i = 0; i < gSpawnedCount; i++)
    {
        free(gSpawnedTrees[i].mesh.segs);
        free(gSpawnedTrees[i].mesh.leaves);
        memset(&gSpawnedTrees[i].mesh, 0, sizeof(TreeMesh));
    }
    gSpawnedCount    = 0;
    gSelectedTreeIdx = -1;
}

// Save all spawned trees to a readable .txt file
static void saveTreesToFile(const char *filename)
{
    FILE *fp = fopen(filename, "w");
    if (!fp) return;

    fprintf(fp, "TREE_COUNT %d\n\n", gSpawnedCount);

    for (int i = 0; i < gSpawnedCount; i++)
    {
        TreeInstance *t = &gSpawnedTrees[i];

        fprintf(fp, "[TREE %d]\n", i);
        fprintf(fp, "TRANSLATE %.6f %.6f %.6f\n", t->translate[0], t->translate[1], t->translate[2]);
        fprintf(fp, "ROTATION  %.6f %.6f %.6f\n", t->rotation[0],  t->rotation[1],  t->rotation[2]);
        fprintf(fp, "SCALE     %.6f %.6f %.6f\n", t->scale[0],     t->scale[1],     t->scale[2]);
        fprintf(fp, "LEAF_RGB  %.6f %.6f %.6f\n", t->leafColor[0], t->leafColor[1], t->leafColor[2]);
        fprintf(fp, "PHASE     %.6f\n", t->phase);
        fprintf(fp, "IS_3D     %d\n", t->is3D);
        fprintf(fp, "STEPS     %d\n", t->stepsPerSpan);
        fprintf(fp, "BASE_STEP %.6f\n", t->baseStep);
        fprintf(fp, "LEAF_SIZE %.6f\n", t->leafSize);
        fprintf(fp, "LEAF_MIN_DEPTH %d\n", t->leafMinDepth);
        fprintf(fp, "NODE_COUNT %d\n", t->nodeCount);

        for (int n = 0; n < t->nodeCount; n++)
        {
            SplineRuleNode *nd = &t->nodes[n];
            fprintf(fp, "NODE %d %.6f %.6f %.6f %d %d %.6f %.6f %.6f %.6f |%s\n",
                    n,
                    nd->pos[0], nd->pos[1], nd->pos[2],
                    nd->useCustomRule,
                    nd->localDepth,
                    nd->stepScale,
                    nd->yaw,
                    nd->pitch,
                    nd->roll,
                    nd->replacement);
        }

        fprintf(fp, "\n");
    }

    fclose(fp);
}

// Load all spawned trees back from the .txt file and rebuild their meshes
static void loadTreesFromFile(const char *filename)
{
    FILE *fp = fopen(filename, "r");
    if (!fp) return;

    clearSpawnedTrees();

    int count = 0;
    if (fscanf(fp, "TREE_COUNT %d\n", &count) != 1)
    {
        fclose(fp);
        return;
    }

    if (count > MAX_SPAWNED_TREES)
        count = MAX_SPAWNED_TREES;

    for (int i = 0; i < count; i++)
    {
        TreeInstance *t = &gSpawnedTrees[i];
        memset(t, 0, sizeof(TreeInstance));

        int dummyIdx = 0;
        fscanf(fp, " [TREE %d]", &dummyIdx);
        fscanf(fp, " TRANSLATE %f %f %f", &t->translate[0], &t->translate[1], &t->translate[2]);
        fscanf(fp, " ROTATION %f %f %f",  &t->rotation[0],  &t->rotation[1],  &t->rotation[2]);
        fscanf(fp, " SCALE %f %f %f",     &t->scale[0],     &t->scale[1],     &t->scale[2]);
        fscanf(fp, " LEAF_RGB %f %f %f",  &t->leafColor[0], &t->leafColor[1], &t->leafColor[2]);
        fscanf(fp, " PHASE %f",           &t->phase);
        fscanf(fp, " IS_3D %d",           &t->is3D);
        fscanf(fp, " STEPS %d",           &t->stepsPerSpan);
        fscanf(fp, " BASE_STEP %f",       &t->baseStep);
        fscanf(fp, " LEAF_SIZE %f",       &t->leafSize);
        fscanf(fp, " LEAF_MIN_DEPTH %d",  &t->leafMinDepth);
        fscanf(fp, " NODE_COUNT %d",      &t->nodeCount);

        if (t->nodeCount > MAX_SPLINE_NODES)
            t->nodeCount = MAX_SPLINE_NODES;

        for (int n = 0; n < t->nodeCount; n++)
        {
            SplineRuleNode *nd = &t->nodes[n];
            int nodeIdx = 0;
            fscanf(fp, " NODE %d %f %f %f %d %d %f %f %f %f |",
                   &nodeIdx,
                   &nd->pos[0], &nd->pos[1], &nd->pos[2],
                   &nd->useCustomRule,
                   &nd->localDepth,
                   &nd->stepScale,
                   &nd->yaw,
                   &nd->pitch,
                   &nd->roll);

            // Read the rest of the line as the replacement rule string
            if (fgets(nd->replacement, sizeof(nd->replacement), fp) != NULL)
            {
                size_t len = strlen(nd->replacement);
                while (len > 0 && (nd->replacement[len - 1] == '\n' || nd->replacement[len - 1] == '\r'))
                    nd->replacement[--len] = '\0';
            }
        }

        rebuildInstanceMesh(t);
    }

    gSpawnedCount = count;
    fclose(fp);
}

void getTreesInScene(void)
{
    ensureDefaultSplineNodes();

    bool changed = false;

    ImGui::Begin("Spline L-System Tree Editor");

    // Indicate what you are currently editing
    if (gSelectedTreeIdx >= 0 && gSelectedTreeIdx < gSpawnedCount)
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f),
                           "Editing: Spawned Tree #%d", gSelectedTreeIdx);
    else
        ImGui::TextColored(ImVec4(0.6f, 0.8f, 1.0f, 1.0f),
                           "Editing: Live Preview Template");

    if (ImGui::CollapsingHeader("Transform (Gizmo)", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::DragFloat3("Translate", gTreeTranslate, 0.1f);
        ImGui::DragFloat3("Rotation",  gTreeRotation,  1.0f, -360.0f, 360.0f);
        ImGui::DragFloat3("Scale",     gTreeScale,     0.05f, 0.01f, 50.0f);
    }

    if (ImGui::CollapsingHeader("Leaf Color", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::SliderFloat("leaf_red",   &leaf_red,   0.0f, 1.0f);
        ImGui::SliderFloat("leaf_green", &leaf_green, 0.0f, 1.0f);
        ImGui::SliderFloat("leaf_blue",  &leaf_blue,  0.0f, 1.0f);
    }

    ImGui::Separator();

    bool is2D = (gTreeIs3D == 0);
    bool is3D = (gTreeIs3D != 0);

    if (ImGui::Checkbox("2D Tree", &is2D))
    {
        gTreeIs3D = is2D ? 0 : 1;
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Checkbox("3D Tree", &is3D))
    {
        gTreeIs3D = is3D ? 1 : 0;
        changed = true;
    }

    if (ImGui::SliderInt("Steps Per Span", &gTreeStepsPerSpan, 1, 12)) changed = true;
    if (ImGui::DragFloat("Base Step",      &gTreeBaseStep, 0.01f, 0.02f, 1.0f)) changed = true;
    if (ImGui::DragFloat("Leaf Size",      &gTreeLeafSize, 0.01f, 0.02f, 1.0f)) changed = true;

    ImGui::Separator();

    if (ImGui::Button("+ Add Control Point") && gSplineNodeCount < MAX_SPLINE_NODES)
    {
        int n = gSplineNodeCount;
        gSplineNodes[n] = gSplineNodes[n - 1];
        gSplineNodes[n].pos[1] += 1.2f;
        gSplineNodes[n].useCustomRule = 0;
        gSplineNodeCount++;
        changed = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("- Remove Last") && gSplineNodeCount > 2)
    {
        gSplineNodeCount--;
        changed = true;
    }

    for (int i = 0; i < gSplineNodeCount; i++)
    {
        ImGui::PushID(i);
        SplineRuleNode *node = &gSplineNodes[i];

        char label[32];
        snprintf(label, sizeof(label), "Node P%d", i);

        if (ImGui::TreeNode(label))
        {
            if (ImGui::DragFloat3("Position", node->pos, 0.05f))
                changed = true;

            if (i > 0)
            {
                bool overrideRule = (node->useCustomRule != 0);
                if (ImGui::Checkbox("Override Rule Here", &overrideRule))
                {
                    node->useCustomRule = overrideRule ? 1 : 0;
                    changed = true;
                }
            }

            if (i == 0 || node->useCustomRule)
            {
                if (ImGui::InputText("Replacement", node->replacement, sizeof(node->replacement)))
                    changed = true;
                if (ImGui::SliderInt("Depth", &node->localDepth, 1, 6))
                    changed = true;
                if (ImGui::DragFloat("Step Scale", &node->stepScale, 0.05f, 0.1f, 3.0f))
                    changed = true;
                if (ImGui::DragFloat("Yaw (+/-)", &node->yaw, 0.5f, -180.0f, 180.0f))
                    changed = true;

                if (gTreeIs3D)
                {
                    if (ImGui::DragFloat("Pitch (&/^)", &node->pitch, 0.5f, -180.0f, 180.0f))
                        changed = true;
                    if (ImGui::DragFloat("Roll (/\\)", &node->roll, 0.5f, -180.0f, 180.0f))
                        changed = true;
                }
            }

            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    // ---- Validate Rules BEFORE Spawn / Save buttons ----
    bool allValid = true;
    for (int i = 0; i < gSplineNodeCount; i++)
    {
        if (i == 0 || gSplineNodes[i].useCustomRule)
        {
            if (!validateRuleString(gSplineNodes[i].replacement,
                                    gSplineNodes[i].localDepth,
                                    gTreeIs3D,
                                    gSplineNodes[i].yaw,
                                    gSplineNodes[i].pitch,
                                    gSplineNodes[i].roll,
                                    gTreeErrorMsg,
                                    sizeof(gTreeErrorMsg)))
            {
                allValid = false;
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f),
                                   "P%d: %s", i, gTreeErrorMsg);
                if (gTreeIs3D)
                    ImGui::TextWrapped("Example 3D rule: F[+X&X][-X^X]/F[+X\\X]");
                break;
            }
        }
    }

    ImGui::Separator();

    // ---- Spawned Trees Manager (Select, Translate, Save, Load) ----
    if (ImGui::CollapsingHeader("Spawned Trees", ImGuiTreeNodeFlags_DefaultOpen))
    {
        if (ImGui::Button("Spawn New Tree") && allValid)
            spawnCurrentTree();
        ImGui::SameLine();
        if (ImGui::Button("Save File"))
            saveTreesToFile("trees_scene.txt");
        ImGui::SameLine();
        if (ImGui::Button("Load File"))
            loadTreesFromFile("trees_scene.txt");

        if (gSelectedTreeIdx >= 0 && gSelectedTreeIdx < gSpawnedCount)
        {
            if (ImGui::Button("Save Selected") && allValid)
                saveSelectedTree();
            ImGui::SameLine();
            if (ImGui::Button("Delete Selected"))
                deleteSelectedTree();
            ImGui::SameLine();
            if (ImGui::Button("Deselect (Preview)"))
                gSelectedTreeIdx = -1;
        }

        if (ImGui::Button("Clear All"))
            clearSpawnedTrees();

        ImGui::Text("Trees: %d / %d", gSpawnedCount, MAX_SPAWNED_TREES);

        for (int i = 0; i < gSpawnedCount; i++)
        {
            char itemLabel[64];
            snprintf(itemLabel, sizeof(itemLabel), "Tree #%d (%.1f, %.1f, %.1f)",
                     i,
                     gSpawnedTrees[i].translate[0],
                     gSpawnedTrees[i].translate[1],
                     gSpawnedTrees[i].translate[2]);

            bool isSelected = (gSelectedTreeIdx == i);
            if (ImGui::Selectable(itemLabel, isSelected))
                loadInstanceIntoEditor(i);
        }
    }

    ImGui::End();

    if (gSelectedTreeIdx >= 0 && gSelectedTreeIdx < gSpawnedCount)
    {
        TreeInstance *sel = &gSpawnedTrees[gSelectedTreeIdx];

        // 1. Live-sync transform & leaf color every frame
        memcpy(sel->translate, gTreeTranslate, sizeof(sel->translate));
        memcpy(sel->rotation,  gTreeRotation,  sizeof(sel->rotation));
        memcpy(sel->scale,     gTreeScale,     sizeof(sel->scale));
        sel->leafColor[0] = leaf_red;
        sel->leafColor[1] = leaf_green;
        sel->leafColor[2] = leaf_blue;

        // 2. Live-sync parameters & rebuild mesh immediately when any slider/input changes
        if (changed && allValid)
        {
            copyEditorToInstance(sel);
            rebuildInstanceMesh(sel);
        }
    }
    
    else if (changed && allValid)
    {
        gTreeNeedsRebuild = 1;
    }

}