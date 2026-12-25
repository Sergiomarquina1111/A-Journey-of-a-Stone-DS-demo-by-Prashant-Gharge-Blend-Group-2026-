// Shree Ganeshay namha

// header files
#include <windows.h>
#include "OGL.h"
#include <stdio.h>  // For File i/o 
#include <stdlib.h> // For "exit()" function

// OpenGL related Header Files
#include <gl/GL.h>
#include <gl/GLU.h>

#include "Timer/include/Timer.h"
#include "Camera/include/Camera.h"
#include "Spline/include/SplineRuntime.h"
#include "Objects/00-include/PSGE_OBJHEADERS.h"

DrawObjectFunc drawObjects[]     = 
{ 
	drawTree, 
	drawStone, 
	grassBlade, 
	grassGrid 
};

UpdateObjectFunc updateObjects[] = 
{ 
	updateTree, 
	updateStone, 
	updateGrassBlade, 
	updateGrassGrid 
};

#ifdef USE_OBJECT_EDITOR
ObjectPanelFunc panelObjects[]   = 
{ 
	getTreesInScene, 
	NULL, 
	NULL, 
	getGrassInScene 
};
#endif

int numDrawObjects = sizeof(drawObjects) / sizeof(drawObjects[0]);

// #define USE_CAMERA_EDITOR

#define USE_IMGUI

#define USE_CAMERA_EDITOR

#ifdef USE_CAMERA_EDITOR
    #include "Editor/include/SplineEditor.h"
#else
    SplinePlayer g_standaloneQueue;
#endif

#ifdef USE_IMGUI
	extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
#endif

// link with opengl import library
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")

#define WIN_WIDTH 800
#define WIN_HEIGHT 600

// Global Function Declarations
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

// Global Variable Declarations
HWND ghwnd = NULL;
HDC ghdc = NULL;
HGLRC ghrc = NULL;
BOOL bFullScreen = FALSE;
DWORD dwStyle;
WINDOWPLACEMENT wpPrev;
FILE* gpFile = NULL;

BOOL bActiveWindow = FALSE;
BOOL bEscapeKeyIsPressed = FALSE;

float angleCube = 0.0f;
float anglePyramid = 0.0f;

// ================CAMERA===================
Camera camera;
//==========================================

// Entry-Point Function
int WINAPI WinMain
(
	HINSTANCE hInstance,
	HINSTANCE hPrevInstance,
	LPSTR lpszCmdLine,
	int iCmdShow
)
{
	// Create Log File
	gpFile = fopen("log.txt", "w");

	if (gpFile == NULL)
	{
		MessageBox(NULL, TEXT("log file creation Failed"), TEXT("ERROR"), MB_OK);
		exit(0);
	}
	else
	{
		fprintf(gpFile, "PSG-Program Started Successfully\n");
	}

	// function declarations
	int initialize(void);
	void render(void);
	void update(void);
	void uninitialize(void);

	// variable declarations
	BOOL bDone = FALSE;
	WNDCLASSEX wndclass;
	HWND hwnd = NULL;
	MSG msg;
	TCHAR lpszAppName[] = TEXT("RTR7_Prashant");

	// 1. Initialization of all members of struct WNDCLASSEX
	wndclass.cbSize        = sizeof(WNDCLASSEX);
	wndclass.style         = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
	wndclass.cbClsExtra    = 0;
	wndclass.cbWndExtra    = 0;
	wndclass.lpfnWndProc   = WndProc;
	wndclass.hInstance     = hInstance;
	wndclass.hbrBackground = 0;
	wndclass.hIcon         = LoadIcon(hInstance, MAKEINTRESOURCE(MYICON));
	wndclass.hCursor       = LoadCursor(NULL, IDC_ARROW);
	wndclass.lpszClassName = lpszAppName;
	wndclass.lpszMenuName  = NULL;
	wndclass.hIconSm       = LoadIcon(hInstance, MAKEINTRESOURCE(MYICON));

	fprintf(gpFile, "PSG-Program Initialised all members of \"wndClass\"\n");

	// 2. Register Above WNDCLASS
	RegisterClassEx(&wndclass);

	fprintf(gpFile, "PSG-Program registered \"wndClass\"\n");

	// Centering
	int screenWidth  = GetSystemMetrics(SM_CXSCREEN);
	int screenHeight = GetSystemMetrics(SM_CYSCREEN);

	// 3. Create Window
	hwnd = CreateWindowEx(
		WS_EX_APPWINDOW,
		lpszAppName,
		TEXT("My First WIN32 RTR-7 Program: Prashant Gharge"),
		WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS | WS_VISIBLE,
		screenWidth / 2 - WIN_WIDTH / 2,
		screenHeight / 2 - WIN_HEIGHT / 2,
		WIN_WIDTH,
		WIN_HEIGHT,
		NULL,
		NULL,
		hInstance,
		NULL
	);

	fprintf(gpFile, "PSG-Window Created Successfully\n");

	// Set global window handle
	ghwnd = hwnd;

	// 4. Show Window
	ShowWindow(hwnd, iCmdShow);

	int iResult = initialize();

	if (iResult != 0)
	{
		fprintf(gpFile, "PSG:WinMain(): \"initialise()\" Function Failed!\n");
		DestroyWindow(hwnd);
	}
	else
	{
		fprintf(gpFile, "PSG:WinMain(): \"initialise()\" Function Succeded!\n");
	}

	fprintf(gpFile, "PSG-Program Showing Window\n");

	// 5. Update the window to paint its background
	UpdateWindow(hwnd);

	fprintf(gpFile, "PSG-Update Window called, executing message loop\n");

	// 6. Game Loop
	while (bDone == FALSE)
	{
		if (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT)
			{
				bDone = TRUE;
			}
			else
			{
				TranslateMessage(&msg);
				DispatchMessage(&msg);
			}
		}
		else
		{
			if (bActiveWindow == TRUE)
			{
				if (bEscapeKeyIsPressed == TRUE)
				{
					bDone = TRUE;
				}

				// render
				render();
				// update
				update();
			}
		}
	}

	SetForegroundWindow(hwnd);
	SetFocus(hwnd);

	// uninitialize
	uninitialize();

	return ((int)msg.wParam);
}

LRESULT CALLBACK WndProc(
	HWND hwnd, UINT iMsg,
	WPARAM wParam, LPARAM lParam
)
{
	// local function declaration
	void toggleFullScreen(void);
	void resize(int, int);
	void uninitialize(void);

	// ImGUI CallBack
	// Give ImGui first dibs on processing window messages (mouse, keyboard, etc.)
	#ifdef USE_IMGUI
		if (ImGui_ImplWin32_WndProcHandler(ghwnd, iMsg, wParam, lParam))
			return true;
	#endif

	// code
	switch (iMsg)
	{
		case WM_CREATE:
			memset(&wpPrev, 0, sizeof(WINDOWPLACEMENT));
			wpPrev.length = sizeof(WINDOWPLACEMENT);
			break;
		case WM_SETFOCUS:
			bActiveWindow = TRUE;
			// ================CAMERA===================
			g_bCameraFirstMouseFrame = TRUE;
			//==========================================
			break;
		case WM_KILLFOCUS:
			bActiveWindow = FALSE;
			break;
		case WM_SIZE:
			resize(LOWORD(lParam), HIWORD(lParam));
			break;
		case WM_KEYDOWN:
			switch (wParam)
			{
				case VK_ESCAPE:
					bEscapeKeyIsPressed = TRUE;
					break;
				default:
					break;
			}
			break;

		case WM_CHAR:
			switch (wParam)
			{
				case 'F':
				case 'f':
					toggleFullScreen();
					bFullScreen = !bFullScreen;
					break;
				// ================CAMERA===================
				case 'M':
				case 'm':
					vCameraToggleMouseLock();
					break;
				//==========================================
				default:
					break;
			}
			break;
		case WM_CLOSE:
			uninitialize();
			break;
		case WM_DESTROY:
			PostQuitMessage(0);
			break;
		default:
			break;
	}

	return (DefWindowProc(hwnd, iMsg, wParam, lParam));
}

void toggleFullScreen(void)
{
	// variable declaration
	MONITORINFO mi;

	// code
	if (bFullScreen == FALSE)
	{
		dwStyle = GetWindowLong(ghwnd, GWL_STYLE);

		if (dwStyle & WS_OVERLAPPEDWINDOW)
		{
			memset(&mi, 0, sizeof(MONITORINFO));
			mi.cbSize = sizeof(MONITORINFO);

			if (GetWindowPlacement(ghwnd, &wpPrev) && GetMonitorInfo(MonitorFromWindow(ghwnd, MONITORINFOF_PRIMARY), &mi))
			{
				SetWindowLong(ghwnd, GWL_STYLE, dwStyle & ~WS_OVERLAPPEDWINDOW);
				SetWindowPos(
					ghwnd,
					HWND_TOP,
					mi.rcMonitor.left,
					mi.rcMonitor.top,
					mi.rcMonitor.right - mi.rcMonitor.left,
					mi.rcMonitor.bottom - mi.rcMonitor.top,
					SWP_NOZORDER | SWP_FRAMECHANGED
				);
			}
		}

		ShowCursor(TRUE);
	}
	else
	{
		SetWindowLong(ghwnd, GWL_STYLE, dwStyle | WS_OVERLAPPEDWINDOW);
		SetWindowPlacement(ghwnd, &wpPrev);
		SetWindowPos(
			ghwnd,
			HWND_TOP,
			0,
			0,
			0,
			0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER | SWP_NOZORDER | SWP_FRAMECHANGED
		);
		ShowCursor(FALSE);
		
	}
}

int initialize(void)
{
	//Function Protos
	void resize(int width, int height);

	// variable declarations
	PIXELFORMATDESCRIPTOR pfd;
	int iPixelFormatIndex;

	memset(&pfd, 0, sizeof(PIXELFORMATDESCRIPTOR));

	pfd.nSize      = sizeof(PIXELFORMATDESCRIPTOR);
	pfd.nVersion   = 1;
	pfd.dwFlags    = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType = PFD_TYPE_RGBA;
	pfd.cRedBits   = 8;
	pfd.cGreenBits = 8;
	pfd.cBlueBits  = 8;
	pfd.cAlphaBits = 8;
	pfd.cDepthBits = 32;

	ghdc = GetDC(ghwnd);

	if (ghdc == NULL)
	{
		return (-1);
	}

	iPixelFormatIndex = ChoosePixelFormat(ghdc, &pfd);

	if (iPixelFormatIndex == 0)
		return -2;

	if (SetPixelFormat(ghdc, iPixelFormatIndex, &pfd) == FALSE)
		return -3;

	ghrc = wglCreateContext(ghdc);

	if (ghrc == NULL)
		return -4;

	if (wglMakeCurrent(ghdc, ghrc) == FALSE)
		return -5;

	// Enable VSync
	typedef BOOL(WINAPI* PFNWGLSWAPINTERVALEXTPROC)(int);
	PFNWGLSWAPINTERVALEXTPROC wglSwapIntervalEXT = NULL;

	wglSwapIntervalEXT = (PFNWGLSWAPINTERVALEXTPROC)wglGetProcAddress("wglSwapIntervalEXT");
	if (wglSwapIntervalEXT)
	{
		wglSwapIntervalEXT(1);
	}

	// Enable Depth
	glShadeModel(GL_SMOOTH);
	glClearDepth(1.0f);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

	// Choose Screen Clearing Color as black
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	
	// ================TIMER & CAMERA===========
	InitTimer(&g_timer);
	vCameraInit(&camera, 0.0f, 0.0f, 3.4f, (float)WIN_WIDTH, (float)WIN_HEIGHT);
	//==========================================

	// Choose Screen Clearing Color as black
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

	// WarmUpResize
	RECT client;
	GetClientRect(ghwnd, &client);
	resize(client.right - client.left, client.bottom - client.top);

	// rebuildSplineTree();

	#ifdef USE_OBJECT_EDITOR
		ObjectEditor_Init(ghwnd);

		for (int i = 0; i < numDrawObjects; i++)
		{
			ObjectEditor_Register(drawObjects[i], updateObjects[i], panelObjects[i], 1, 1);
		}

		// Auto-load saved transforms and update flags if the file exists
		if (ObjectEditor_LoadFromFile("objects_scene.txt"))
		{
			fprintf(gpFile, "ObjectEditor: Loaded objects_scene.txt\n");
		}
		else
		{
			fprintf(gpFile, "ObjectEditor: No objects_scene.txt loaded (using defaults)\n");
		}
	#endif


	// #ifdef USE_CAMERA_EDITOR
	// 	IMGUI_INIT(ghwnd);
	// #else
	// 	if (bSplineLibLoadFromFile("Splines.txt") == TRUE)
	// 	{
	// 		vSplineQueueStartFromLib(&g_standaloneQueue);
	// 	}
	// #endif

	return 0;
}

void resize(int width, int height)
{
    if (height <= 0)
        height = 1;

    camera.fAspectRatio = (GLfloat)width / (GLfloat)height;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glViewport(0, 0, (GLsizei)width, (GLsizei)height);

    gluPerspective(camera.fFov, camera.fAspectRatio, camera.fNearZ, 8000.0f);
}

void render(void)
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Cube Transformation
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // ================CAMERA===================
    vCameraApply(&camera);
    //==========================================

	glTranslatef(0.0f, 0.0f, -3.0f);

	#ifdef USE_OBJECT_EDITOR
		// Renders all registered objects with their saved transforms from the Object Editor
		ObjectEditor_RenderScene();

		// Draw the ImGui Object Editor UI overlay on top
		ObjectEditor_RenderUI();
	#else
		// Non-editor build: render every object in drawObjects[] with default transforms
		float defaultScale[3]     = { 1.0f, 1.0f, 1.0f };
		float defaultTranslate[3] = { 0.0f, 0.0f, 0.0f };
		float defaultRotate[3]    = { 0.0f, 0.0f, 0.0f };

		for (int i = 0; i < numDrawObjects; i++)
		{
			if (drawObjects[i] != NULL)
			{
				drawObjects[i](defaultScale, defaultTranslate, defaultRotate, 0);
			}
		}
	#endif

	// #ifdef USE_CAMERA_EDITOR
	// 	IMGUI_DISPLAY();
	// #endif

	SwapBuffers(ghdc);
}

void update(void)
{
    UpdateTimer(&g_timer);
    float fDeltaTime = TIMER_GET_DELTA(&g_timer);

    #ifdef USE_OBJECT_EDITOR
        ObjectEditor_Update(fDeltaTime);
    #else
        float defaultScale[3]     = { 1.0f, 1.0f, 1.0f };
        float defaultTranslate[3] = { 0.0f, 0.0f, 0.0f };
        float defaultRotate[3]    = { 0.0f, 0.0f, 0.0f };

        for (int i = 0; i < numDrawObjects; i++)
        {
            if (updateObjects[i] != NULL)
            {
                updateObjects[i](defaultScale, defaultTranslate, defaultRotate, fDeltaTime);
            }
        }
    #endif

    #ifdef USE_CAMERA_EDITOR
        vCameraUpdate(&camera, fDeltaTime);
    #else
        if (SPLINE_IS_PLAYING(&g_standaloneQueue))
        {
            vSplinePlayerStep(&g_standaloneQueue, &camera, fDeltaTime);
        }
        else
        {
            vCameraUpdate(&camera, fDeltaTime);
        }
    #endif
}

void uninitialize(void)
{
	// Clean up procedural tree mesh memory
    freeSplineTree();

	#ifdef USE_OBJECT_EDITOR
		// Shut down ImGui and its Win32/OpenGL2 backends
		ObjectEditor_Shutdown();
	#endif

	// #ifdef USE_CAMERA_EDITOR
	// 	IMGUI_UNINIT();
	// #else
	// 	vSplinePlayerStop(&g_standaloneQueue);
	// #endif

	// ================CAMERA===================
	CAMERA_CLEANUP();
	//==========================================

	if (bFullScreen == TRUE)
	{
		toggleFullScreen();
		bFullScreen = FALSE;
	}

	if (wglGetCurrentContext() == ghrc)
	{
		wglMakeCurrent(NULL, NULL);
	}

	if (ghrc)
	{
		wglDeleteContext(ghrc);
		ghrc = NULL;
	}

	if (ghdc)
	{
		ReleaseDC(ghwnd, ghdc);
		ghdc = NULL;
	}

	if (ghwnd)
	{
		DestroyWindow(ghwnd);
		ghwnd = NULL;
	}

	if (gpFile)
	{
		fprintf(gpFile, "Program Terminated Succesfully\n");
		fclose(gpFile);
		gpFile = NULL;
	}
}