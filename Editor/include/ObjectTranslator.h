#ifndef OBJECT_TRANSLATOR_H
#define OBJECT_TRANSLATOR_H

// Comment this single line out to disable the Object Editor everywhere
#define USE_OBJECT_EDITOR

#ifdef USE_OBJECT_EDITOR

#ifdef __cplusplus
extern "C" {
#endif

// Draw & Update function pointer typedefs
typedef void (*ObjectPanelFunc)(void);
typedef void (*DrawObjectFunc)(float* scale, float* translate, float* rotate, int isEditorRequired);
typedef void (*UpdateObjectFunc)(float* scale, float* translate, float* rotate, float deltaTime);

#define MAX_SCENE_OBJECTS 128

typedef struct {
    float scale[3];
    float translate[3];
    float rotate[3];
} ObjectTransform;

typedef struct {
    DrawObjectFunc drawFunc;
    UpdateObjectFunc updateFunc;
    ObjectPanelFunc panelFunc; // Optional custom ImGui panel (e.g. getTreesInScene)
    ObjectTransform transform; // Stores this specific object's saved values
    int isEditorRequired;      // 1 = editable in ImGui, 0 = locked/hidden from editor list
    int isUpdateEnabled;       // 1 = update runs, 0 = update paused
    int isRenderEnabled;       // 1 = rendered, 0 = hidden
    int isPanelOpen;           // 1 = separate control panel window is open, 0 = closed
} SceneObject;

// Lifecycle & Setup (Win32 + OpenGL2)
void ObjectEditor_Init(void* hwnd);
void ObjectEditor_Shutdown(void);

// Only 4 parameters!
int ObjectEditor_Register
(
    DrawObjectFunc drawFunc,
    UpdateObjectFunc updateFunc,
    ObjectPanelFunc panelFunc,
    int isEditorRequired,
    int isUpdateEnabled
);

// Frame Loop
void ObjectEditor_Update(float deltaTime);
void ObjectEditor_RenderScene(void);
void ObjectEditor_RenderUI(void);

// Enable / Disable Updates from code
void ObjectEditor_SetUpdateEnabled(int objectId, int enable);
void ObjectEditor_SetAllUpdatesEnabled(int enable);
// Enable / Disable Rendering from code
void ObjectEditor_SetRenderEnabled(int objectId, int enable);
void ObjectEditor_SetAllRendersEnabled(int enable);

// Save / Load all object transforms and update flags (returns 1 on success, 0 on failure)
int  ObjectEditor_SaveToFile(const char* filename);
int  ObjectEditor_LoadFromFile(const char* filename);
// Attach an optional custom ImGui control panel to an object
void ObjectEditor_SetPanelFunc(int objectId, ObjectPanelFunc panelFunc);

#ifdef __cplusplus
}
#endif

#endif // USE_OBJECT_EDITOR

#endif // OBJECT_TRANSLATOR_H