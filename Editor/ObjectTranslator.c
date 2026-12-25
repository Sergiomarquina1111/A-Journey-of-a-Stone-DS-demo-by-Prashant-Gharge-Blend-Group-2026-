#include "./include/ObjectTranslator.h"

#ifdef USE_OBJECT_EDITOR

#include <windows.h>
#include <gl/GL.h>
#include <gl/GLU.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../ImGUI/imgui.h"
#include "../ImGUI/imgui_impl_win32.h"
#include "../ImGUI/imgui_impl_opengl2.h"
#include "../Objects/00-include/PSGE_OBJHEADERS.h"

static SceneObject g_objects[MAX_SCENE_OBJECTS];
static int g_objectCount = 0;

// Single 1D global transform arrays used as the active editor workspace
static float gScale[3]     = { 1.0f, 1.0f, 1.0f };
static float gTranslate[3] = { 0.0f, 0.0f, 0.0f };
static float gRotate[3]    = { 0.0f, 0.0f, 0.0f };

// Stores indices ONLY for objects where isEditorRequired == 1
static int g_editableIndices[MAX_SCENE_OBJECTS];
static int g_editableCount = 0;

static int g_selectedEditableIdx = 0;
static int g_showEditor = 1;

#define OBJECT_SCENE_FILE "objects_scene.txt"
static char g_statusMsg[128] = "";

// Helper: copy an object's saved transform into the active 1D globals
static void LoadTransformToGlobals(const ObjectTransform* t)
{
    memcpy(gScale,     t->scale,     sizeof(gScale));
    memcpy(gTranslate, t->translate, sizeof(gTranslate));
    memcpy(gRotate,    t->rotate,    sizeof(gRotate));
}

// Helper: save the active 1D globals back into the selected object's transform
static void SaveGlobalsToTransform(ObjectTransform* t)
{
    memcpy(t->scale,     gScale,     sizeof(gScale));
    memcpy(t->translate, gTranslate, sizeof(gTranslate));
    memcpy(t->rotate,    gRotate,    sizeof(gRotate));
}

void ObjectEditor_Init(void* hwnd)
{
    g_objectCount = 0;
    g_editableCount = 0;
    g_selectedEditableIdx = 0;
    memset(g_objects, 0, sizeof(g_objects));
    memset(g_editableIndices, 0, sizeof(g_editableIndices));

    gScale[0] = gScale[1] = gScale[2] = 1.0f;
    gTranslate[0] = gTranslate[1] = gTranslate[2] = 0.0f;
    gRotate[0] = gRotate[1] = gRotate[2] = 0.0f;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init((HWND)hwnd);
    ImGui_ImplOpenGL2_Init();
}

void ObjectEditor_Shutdown(void)
{
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}

int ObjectEditor_Register
(
    DrawObjectFunc drawFunc,
    UpdateObjectFunc updateFunc,
    ObjectPanelFunc panelFunc,
    int isEditorRequired,
    int isUpdateEnabled
)
{
    if (g_objectCount >= MAX_SCENE_OBJECTS || drawFunc == NULL)
        return -1;

    int id = g_objectCount++;
    SceneObject* obj = &g_objects[id];

    obj->drawFunc = drawFunc;
    obj->updateFunc = updateFunc;
    obj->isEditorRequired = isEditorRequired;
    obj->isUpdateEnabled = isUpdateEnabled;
    obj->isRenderEnabled = 1;
    obj->panelFunc = panelFunc;
    obj->isPanelOpen = 0;

    // Initialize this object's personal saved transform
    obj->transform.scale[0]     = 1.0f; 
    obj->transform.scale[1]     = 1.0f; 
    obj->transform.scale[2]     = 1.0f;
        
    obj->transform.translate[0] = 0.0f;
    obj->transform.translate[1] = 0.0f;
    obj->transform.translate[2] = -6.0f; // Push in front of the camera
    
    obj->transform.rotate[0]    = 0.0f; 
    obj->transform.rotate[1]    = 0.0f; 
    obj->transform.rotate[2]    = 0.0f;


    if (isEditorRequired == 1)
    {
        g_editableIndices[g_editableCount] = id;

        // Auto-load the first editable object into the 1D global arrays
        if (g_editableCount == 0)
        {
            LoadTransformToGlobals(&obj->transform);
        }

        g_editableCount++;
    }

    return id;
}

void ObjectEditor_Update(float deltaTime)
{
    for (int i = 0; i < g_objectCount; i++)
    {
        SceneObject* obj = &g_objects[i];
        if (obj->updateFunc != NULL && obj->isUpdateEnabled)
        {
            obj->updateFunc(obj->transform.scale, obj->transform.translate, obj->transform.rotate, deltaTime);
        }
    }

    // Keep the active 1D globals in sync if the selected object is being animated
    if (g_editableCount > 0)
    {
        int activeId = g_editableIndices[g_selectedEditableIdx];
        LoadTransformToGlobals(&g_objects[activeId].transform);
    }
}

void ObjectEditor_RenderScene(void)
{
    int activeId = (g_editableCount > 0) ? g_editableIndices[g_selectedEditableIdx] : -1;

    for (int i = 0; i < g_objectCount; i++)
    {
        SceneObject* obj = &g_objects[i];
        if (obj->drawFunc != NULL && obj->isRenderEnabled)
        {
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();

            // Actually move, rotate, and scale the object in OpenGL
            glTranslatef(obj->transform.translate[0],
                         obj->transform.translate[1],
                         obj->transform.translate[2]);
            glRotatef(obj->transform.rotate[0], 1.0f, 0.0f, 0.0f);
            glRotatef(obj->transform.rotate[1], 0.0f, 1.0f, 0.0f);
            glRotatef(obj->transform.rotate[2], 0.0f, 0.0f, 1.0f);
            glScalef(obj->transform.scale[0],
                     obj->transform.scale[1],
                     obj->transform.scale[2]);

            // 1 only for the currently selected editable object
            int isSelected = (i == activeId) ? 1 : 0;

            obj->drawFunc(obj->transform.scale,
                          obj->transform.translate,
                          obj->transform.rotate,
                          isSelected);

            glPopMatrix();
        }
    }
}

void ObjectEditor_RenderUI(void)
{
    if (!g_showEditor)
        return;

    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowSize(ImVec2(360, 420), ImGuiCond_FirstUseEver);
    ImGui::Begin("Object Editor");

    if (ImGui::Button("Resume All Updates"))
        ObjectEditor_SetAllUpdatesEnabled(1);
    ImGui::SameLine();
    if (ImGui::Button("Pause All Updates"))
        ObjectEditor_SetAllUpdatesEnabled(0);

    if (ImGui::Button("Show All"))
        ObjectEditor_SetAllRendersEnabled(1);
    ImGui::SameLine();
    if (ImGui::Button("Hide All"))
        ObjectEditor_SetAllRendersEnabled(0);

    ImGui::Separator();

    if (g_editableCount == 0)
    {
        ImGui::Text("No editable objects (isEditorRequired == 1).");
    }
    else
    {
        ImGui::Text("Editable Objects (%d):", g_editableCount);
        
        for (int i = 0; i < g_editableCount; i++)
        {
            int objId = g_editableIndices[i];
            SceneObject* item = &g_objects[objId];

            ImGui::PushID(objId);

            bool renderOn = (item->isRenderEnabled != 0);
            if (ImGui::Checkbox("##render", &renderOn))
            {
                item->isRenderEnabled = renderOn ? 1 : 0;
            }
            ImGui::SameLine();

            char label[32];
            sprintf_s(label, sizeof(label), "Object %d", objId);

            bool isSelected = (g_selectedEditableIdx == i);

            if (ImGui::Selectable(label, isSelected))
            {
                // Save current object's transform before switching
                int prevId = g_editableIndices[g_selectedEditableIdx];
                SaveGlobalsToTransform(&g_objects[prevId].transform);

                if (prevId != objId)
                {
                    g_objects[prevId].isPanelOpen = 0;
                }

                // Switch selection and load the new object's saved transform
                g_selectedEditableIdx = i;
                LoadTransformToGlobals(&item->transform);

                if (item->panelFunc != NULL)
                {
                    item->isPanelOpen = 1;
                }
            }

            ImGui::PopID();
        }

        ImGui::Separator();

        int activeId = g_editableIndices[g_selectedEditableIdx];
        SceneObject* obj = &g_objects[activeId];

        ImGui::Text("Selected: Object %d", activeId);

        bool updateOn = (obj->isUpdateEnabled != 0);
        if (ImGui::Checkbox("Enable Update", &updateOn))
        {
            obj->isUpdateEnabled = updateOn ? 1 : 0;
        }

        if (obj->panelFunc != NULL)
        {
            bool panelOpen = (obj->isPanelOpen != 0);
            if (ImGui::Checkbox("Show Control Panel", &panelOpen))
            {
                obj->isPanelOpen = panelOpen ? 1 : 0;
            }
        }

        // Edit the single 1D global arrays; if changed, save back to the object
        bool changed = false;
        changed |= ImGui::DragFloat3("Translate", gTranslate, 0.05f, -100.0f, 100.0f, "%.2f");
        changed |= ImGui::DragFloat3("Rotate",    gRotate,    1.0f,  -360.0f, 360.0f, "%.1f");
        changed |= ImGui::DragFloat3("Scale",     gScale,     0.05f,   0.01f,  20.0f, "%.2f");

        if (changed)
        {
            SaveGlobalsToTransform(&obj->transform);
        }

        ImGui::Spacing();

        if (ImGui::Button("Reset Transform"))
        {
            gTranslate[0] = gTranslate[1] = gTranslate[2] = 0.0f;
            gRotate[0]    = gRotate[1]    = gRotate[2]    = 0.0f;
            gScale[0]     = gScale[1]     = gScale[2]     = 1.0f;
            SaveGlobalsToTransform(&obj->transform);
        }
        ImGui::SameLine();
        if (ImGui::Button("Print Values"))
        {
            printf("[Object %d]\n", activeId);
            printf("  translate = { %.2ff, %.2ff, %.2ff };\n", gTranslate[0], gTranslate[1], gTranslate[2]);
            printf("  rotate    = { %.1ff, %.1ff, %.1ff };\n", gRotate[0],    gRotate[1],    gRotate[2]);
            printf("  scale     = { %.2ff, %.2ff, %.2ff };\n", gScale[0],     gScale[1],     gScale[2]);
        }

        if (ImGui::Button("Save Scene"))
        {
            if (ObjectEditor_SaveToFile(OBJECT_SCENE_FILE))
                sprintf_s(g_statusMsg, sizeof(g_statusMsg), "Saved to %s", OBJECT_SCENE_FILE);
            else
                sprintf_s(g_statusMsg, sizeof(g_statusMsg), "Failed to save %s", OBJECT_SCENE_FILE);
        }
        ImGui::SameLine();
        if (ImGui::Button("Load Scene"))
        {
            if (ObjectEditor_LoadFromFile(OBJECT_SCENE_FILE))
                sprintf_s(g_statusMsg, sizeof(g_statusMsg), "Loaded %s", OBJECT_SCENE_FILE);
            else
                sprintf_s(g_statusMsg, sizeof(g_statusMsg), "Could not load %s", OBJECT_SCENE_FILE);
        }

        if (g_statusMsg[0] != '\0')
        {
            ImGui::Text("%s", g_statusMsg);
        }
    }

    ImGui::End();

    // Draw the selected object's custom ImGui control panel (if open)
    if (g_editableCount > 0)
    {
        int activeId = g_editableIndices[g_selectedEditableIdx];
        SceneObject* activeObj = &g_objects[activeId];
        if (activeObj->isPanelOpen && activeObj->panelFunc != NULL)
        {
            activeObj->panelFunc();
        }
    }

    ImGui::Render();
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}

void ObjectEditor_SetUpdateEnabled(int objectId, int enable)
{
    if (objectId < 0 || objectId >= g_objectCount)
        return;
    g_objects[objectId].isUpdateEnabled = enable ? 1 : 0;
}

void ObjectEditor_SetAllUpdatesEnabled(int enable)
{
    int state = enable ? 1 : 0;
    for (int i = 0; i < g_objectCount; i++)
    {
        g_objects[i].isUpdateEnabled = state;
    }
}

void ObjectEditor_SetRenderEnabled(int objectId, int enable)
{
    if (objectId < 0 || objectId >= g_objectCount)
        return;
    g_objects[objectId].isRenderEnabled = enable ? 1 : 0;
}

void ObjectEditor_SetAllRendersEnabled(int enable)
{
    int state = enable ? 1 : 0;
    for (int i = 0; i < g_objectCount; i++)
    {
        g_objects[i].isRenderEnabled = state;
    }
}

void ObjectEditor_SetPanelFunc(int objectId, ObjectPanelFunc panelFunc)
{
    if (objectId < 0 || objectId >= g_objectCount)
        return;

    g_objects[objectId].panelFunc = panelFunc;
    if (panelFunc == NULL)
    {
        g_objects[objectId].isPanelOpen = 0;
    }
}

int ObjectEditor_SaveToFile(const char* filename)
{
    if (filename == NULL || filename[0] == '\0')
        return 0;

    // Make sure the currently selected object's active globals are saved first
    if (g_editableCount > 0)
    {
        int activeId = g_editableIndices[g_selectedEditableIdx];
        SaveGlobalsToTransform(&g_objects[activeId].transform);
    }

    FILE* fp = fopen(filename, "w");
    if (!fp)
        return 0;

    fprintf(fp, "OBJECT_COUNT %d\n\n", g_objectCount);

    for (int i = 0; i < g_objectCount; i++)
    {
        const SceneObject* obj = &g_objects[i];

        fprintf(fp, "[OBJECT %d]\n", i);
        fprintf(fp, "TRANSLATE %.6f %.6f %.6f\n",
                obj->transform.translate[0],
                obj->transform.translate[1],
                obj->transform.translate[2]);
        fprintf(fp, "ROTATE    %.6f %.6f %.6f\n",
                obj->transform.rotate[0],
                obj->transform.rotate[1],
                obj->transform.rotate[2]);
        fprintf(fp, "SCALE     %.6f %.6f %.6f\n",
                obj->transform.scale[0],
                obj->transform.scale[1],
                obj->transform.scale[2]);
        fprintf(fp, "UPDATE_ON %d\n", obj->isUpdateEnabled);
        fprintf(fp, "RENDER_ON %d\n\n", obj->isRenderEnabled);
    }

    fclose(fp);
    return 1;
}

int ObjectEditor_LoadFromFile(const char* filename)
{
    if (filename == NULL || filename[0] == '\0')
        return 0;

    FILE* fp = fopen(filename, "r");
    if (!fp)
        return 0;

    int count = 0;
    if (fscanf(fp, "OBJECT_COUNT %d", &count) != 1 || count < 0)
    {
        fclose(fp);
        return 0;
    }

    int ok = 1;
    for (int i = 0; i < count; i++)
    {
        int objId = -1;
        float tx, ty, tz;
        float rx, ry, rz;
        float sx, sy, sz;
        int updateOn = 1;
        int renderOn = 1;

        if (fscanf(fp, " [OBJECT %d]", &objId) != 1 ||
            fscanf(fp, " TRANSLATE %f %f %f", &tx, &ty, &tz) != 3 ||
            fscanf(fp, " ROTATE %f %f %f", &rx, &ry, &rz) != 3 ||
            fscanf(fp, " SCALE %f %f %f", &sx, &sy, &sz) != 3 ||
            fscanf(fp, " UPDATE_ON %d", &updateOn) != 1)
        {
            ok = 0;
            break;
        }

        
        // rewinds if loading an older objects_scene.txt that lacks RENDER_ON
        long pos = ftell(fp);
        if (fscanf(fp, " RENDER_ON %d", &renderOn) != 1)
        {
            if (pos != -1L)
                fseek(fp, pos, SEEK_SET);
            renderOn = 1;
        }

        if (objId >= 0 && objId < g_objectCount)
        {
            SceneObject* obj = &g_objects[objId];
            obj->transform.translate[0] = tx;
            obj->transform.translate[1] = ty;
            obj->transform.translate[2] = tz;

            obj->transform.rotate[0] = rx;
            obj->transform.rotate[1] = ry;
            obj->transform.rotate[2] = rz;

            obj->transform.scale[0] = sx;
            obj->transform.scale[1] = sy;
            obj->transform.scale[2] = sz;

            obj->isUpdateEnabled = updateOn ? 1 : 0;
            obj->isRenderEnabled = renderOn ? 1 : 0;
        }
    }

    fclose(fp);

    // Refresh the active 1D globals so sliders reflect the loaded values immediately
    if (g_editableCount > 0)
    {
        int activeId = g_editableIndices[g_selectedEditableIdx];
        LoadTransformToGlobals(&g_objects[activeId].transform);
    }

    return ok;
}

#endif // USE_OBJECT_EDITOR