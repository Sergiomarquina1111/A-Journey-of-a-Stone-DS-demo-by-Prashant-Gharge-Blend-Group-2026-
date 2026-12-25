#ifndef EDITOR_H
#define EDITOR_H

#ifdef USE_CAMERA_EDITOR

#include <windows.h>
#include "../../ImGUI/imgui.h"
#include "../../ImGUI/imgui_impl_win32.h"
#include "../../ImGUI/imgui_impl_opengl2.h"

extern HWND ghwnd;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#ifdef __cplusplus
extern "C" {
#endif

void IMGUI_INIT(HWND ghwnd);
void IMGUI_DISPLAY(void);
void IMGUI_UNINIT(void);

#ifdef __cplusplus
}
#endif

#endif // USE_EDITOR
#endif // EDITOR_H