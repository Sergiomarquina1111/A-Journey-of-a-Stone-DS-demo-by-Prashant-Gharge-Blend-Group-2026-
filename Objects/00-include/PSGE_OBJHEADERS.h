/*
 * Declarations, shared data types, and settings for procedural tree generation.
 * Define the extern variables in exactly one .c file.
 */

#ifndef PSGE_OBJHEADERS_H
#define PSGE_OBJHEADERS_H

#include <windows.h>
#include <stddef.h>
#include "../Editor/include/ObjectTranslator.h"


// Draw function pointer: (scale, translate, rotate, isEditorRequired)
typedef void (*DrawObjectFunc)(float* scale, float* translate, float* rotate, int isEditorRequired);

// Update function pointer: (scale, translate, rotate, deltaTime)
typedef void (*UpdateObjectFunc)(float* scale, float* translate, float* rotate, float deltaTime);

#ifdef __cplusplus
extern "C" {
#endif

//======================Spline Tree======================================

// Basic limits so we know how big our arrays can be
#define MAX_TREE_DEPTH   64
#define MAX_SPLINE_NODES 16

// Wind tuning constants
#define TREE_SWAY_X           0.12f
#define TREE_SWAY_SPEED       1.6f
#define TREE_LEAF_FLUTTER     0.03f
#define TREE_LEAF_FLUT_SPEED  4.0f

// Represents our "3D Pen" as it walks and grows the tree
typedef struct
{
    float x, y, z;              // Current position in 3D space

    float HeaderVector[3];      // Heading (Forward) direction arrow
    float LeftVector[3];        // Left direction arrow
    float UpVector[3];          // Up direction arrow
} AntTracer;

// A single control point along the Catmull-Rom spine.
// Defines BOTH a 3D position AND optional L-system rule overrides.
typedef struct
{
    float pos[3];            // Control point position (x, y, z)
    char  replacement[128];  // Rule for 'X' starting at this node
    int   localDepth;        // Recursion depth for branches spawned here
    float yaw;               // Rotation around U (+/-) in degrees
    float pitch;             // Rotation around L (&/^) in degrees
    float roll;              // Rotation around H (/ \) in degrees
    float stepScale;         // Branch length multiplier at this node
    int   useCustomRule;     // 1 = switch rule here, 0 = inherit previous
} SplineRuleNode;

// A single branch segment (later drawn as two crossed quads)
typedef struct
{
    float x1, y1, z1;        // Start of the branch piece
    float x2, y2, z2;        // End of the branch piece
    float L[3], U[3];        // Local Left & Up axes for 3D thickness
    float w1, w2;            // Half-width at start and end (for tapering)
    int   depth;             // Branch depth level
} Segment;

// A single leaf (two crossed triangles = 6 vertices)
typedef struct
{
    float base[3];
    float H[3];     // Header (direction leaf grows)
    float L[3];     // Left   (leaf width axis)
    float U[3];     // Up     (arch/droop axis)
    float size;
    float shade;
} Leaf;

// The finished tree mesh ready for OpenGL rendering
typedef struct
{
    Segment *segs;           // Dynamic array of branch segments
    int      segCount;       // How many segments are currently stored
    int      segCap;         // How many segments can fit before resizing

    Leaf    *leaves;         // Dynamic array of leaves
    int      leafCount;      // How many leaves are currently stored
    int      leafCap;        // How many leaves can fit before resizing

    float    maxY;           // Tallest Y point (used for wind sway)
    float    maxExtent;      // Farthest distance from origin
} TreeMesh;

#define MAX_SPAWNED_TREES 64
typedef struct
{
    TreeMesh       mesh;
    // Transform
    float          translate[3];
    float          rotation[3];
    float          scale[3];
    float          phase;
    // Saved generator parameters so this tree can be re-edited later
    SplineRuleNode nodes[MAX_SPLINE_NODES];
    int            nodeCount;
    int            is3D;
    int            stepsPerSpan;
    float          baseStep;
    float          leafSize;
    int            leafMinDepth;
    float          leafColor[3];
} TreeInstance;

static TreeInstance gSpawnedTrees[MAX_SPAWNED_TREES];
static int          gSpawnedCount    = 0;
static int          gSelectedTreeIdx = -1; // -1 = Preview template, >= 0 = Spawned tree index

// ============================================================
// Global Editable Tree State (DEFINED in SplineTree.c, EXTERN here)
// ============================================================
extern TreeMesh       gMesh;
extern SplineRuleNode gSplineNodes[MAX_SPLINE_NODES];
extern int            gSplineNodeCount;

extern int            gTreeIs3D;          // 0 = 2D, 1 = 3D
extern int            gTreeStepsPerSpan;  // Trunk smoothness between pins
extern float          gTreeBaseStep;      // Base branch step length
extern float          gTreeLeafSize;      // Size of each leaf
extern int            gTreeLeafMinDepth;  // Minimum bracket depth to spawn leaves
extern float          gTreeTime;          // Animation timer for wind sway
extern int            gTreeNeedsRebuild;  // Set to 1 whenever any node/param changes

// ============================================================
// Spline Tree Function Prototypes
// ============================================================
int validateRuleString(const char *replacement, int depth, int is3D,
                            float yaw, float pitch, float roll,
                            char *outErr, size_t errSize);

TreeMesh buildSplineTreeMesh(const SplineRuleNode *nodes, int nodeCount,
                             int stepsPerSpan, float baseStep,
                             float leafSz, int is3D, int leafMinDepth);

void  rebuildSplineTree(void);
void  drawTree(float *scale, float *translate, float *rotation,int isEditorRequired);
void  freeSplineTree(void);

// =================== EmoStone Character Definitions ===================
void drawStone(float* scale, float* translate, float* rotate, int isEditorRequired);
void BringMeStone(float* translation, float* scale, float* rotation, float time, int animationState, int emotionState, float* eyeBlink, float* eyeLook);
void drawEmoStone(float* translation, float* scale, float* rotation, float time, int animationState, int emotionState, float* eyeBlink, float* eyeLook);
void drawSphere(float radius, float *translation, float* scale);

void updateTree(float* scale, float* translate, float* rotate, float deltaTime);
void updateStone(float* scale, float* translate, float* rotate, float deltaTime);


// ==============Grass Blade
typedef struct 
{
    float height;
    float maxWidth;
    float bend;
    float yaw;
    int slices;
    float windOffset;
} GrassBlade;

/* Global blade properties accessible from any file */
extern GrassBlade blade;

/* Single function to initialize defaults (if unset) and render the blade */
void grassBlade(float *scale, float *translate, float *rotate, int isEditorRequired);
void grassGrid(float* scale, float* translate, float* rotate, int isEditorRequired);
void updateGrassBlade(float* scale, float* translate, float* rotate, float deltaTime);
void updateGrassGrid(float* scale, float* translate, float* rotate, float deltaTime);
void getGrassInScene(void);


// Function pointer array matching:
// void (*)(float *scale, float *translate, float *rotate, int isEditorRequired)
extern DrawObjectFunc drawObjects[];
extern UpdateObjectFunc updateObjects[];
extern int numDrawObjects;

#ifdef __cplusplus
}
#endif

// ImGui Editor entry point (implemented in TreeEditor.cpp)
#ifdef __cplusplus
void getTreesInScene(void);
#endif

#endif // PSGE_OBJHEADERS_H