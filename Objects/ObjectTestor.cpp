// Shree Ganeshay namha

// header files
#include <windows.h>
#include "OGL.h"
#include <stdio.h> // For File i/o 
#include <stdlib.h> // For "exit()" function

//OpenGL related Header Files
#include <gl/GL.h>
#include <gl/GLU.h>
#include "./00-include/PSGE_OBJHEADERS.h"

#include "../ImGUI/imgui.h"
#include "../ImGUI/imgui_impl_win32.h"
#include "../ImGUI/imgui_impl_opengl2.h"
#include "../Camera/include/Camera.h"

// link with opengl import library
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")

#define WIN_WIDTH 800
#define WIN_HEIGHT 600

// CUI sathi stdio.h GUI saathi windows.h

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

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT IMGUI_WNDPROC(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    return ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam);
}

void IMGUI_INIT(HWND hwnd)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplOpenGL2_Init();
}

void IMGUI_DISPLAY(void)
{
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // Renders the tree editor panel AND calls drawTree()
    getTreesInScene();

    ImGui::Render();
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
}

void IMGUI_UNINIT(void)
{
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}
// Entry-Point Function
int WINAPI WinMain
(
	HINSTANCE hInstance,
	HINSTANCE hPrevInstance,
	LPSTR lpszCmdLine,
	int iCmdShow// internalyy yoo iCmdShow SW_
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
	int initialize(void); // jee rendering sathi lagnara initialization ithe karnaar
	void render(void);	  // here animation will happen
	void update(void);	  // 
	void uninitialize(void);

	// variable declarations
	BOOL bDone = FALSE;
	WNDCLASSEX wndclass;
	HWND hwnd = NULL;
	MSG msg;
	TCHAR lpszAppName[] = TEXT("RTR7_Prashant");

	
	// 1. Initialization of all members of struct WNDCLASSEX

	wndclass.cbSize		        =   sizeof(WNDCLASSEX); //----------------------------------Nantrr alaa
	wndclass.style		        =   CS_HREDRAW | CS_VREDRAW | CS_OWNDC;// CS mahnjhe Class Style
	wndclass.cbClsExtra         =   0;
	wndclass.cbWndExtra         =   0;
	wndclass.lpfnWndProc        =   WndProc;
	wndclass.hInstance          =   hInstance;
	wndclass.hbrBackground      =   0;// My 1st api
	wndclass.hIcon		        =   LoadIcon(hInstance, MAKEINTRESOURCE(MYICON));// 2nd api
	wndclass.hCursor            =   LoadCursor(NULL, IDC_ARROW);// 3rd api
	wndclass.lpszClassName      =   lpszAppName;
	wndclass.lpszMenuName       =   NULL;													
	wndclass.hIconSm            =   LoadIcon(hInstance, MAKEINTRESOURCE(MYICON));//-----------------------Nantr aala (Sm Stands for Small)
	
	fprintf(gpFile, "PSG-Program Initialised all members of \"wndClass\"\n");

	// 2. Register Above WNDCLASS
	RegisterClassEx(&wndclass); // My 4th api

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
		screenWidth/2 - WIN_WIDTH/2,// x co-ordinate
		screenHeight/2 - WIN_HEIGHT/2,// y co-oridnate
		WIN_WIDTH,// Width
		WIN_HEIGHT,// Height
		NULL,// Parent Window Handle (BACH chi goshta)
		NULL,
		hInstance,
		NULL
	);// 5th API

	fprintf(gpFile, "PSG-Window Created Successfully\n");

	// Set global window handle
	ghwnd = hwnd;

	// 4. Show Window
	ShowWindow(hwnd, iCmdShow);// 6th API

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
	UpdateWindow(hwnd);// 7th API

	fprintf(gpFile, "PSG-Update Window called, executing message loop\n");

	// 6. Game Loop----heart system	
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
	
	return((int)msg.wParam);
}

LRESULT CALLBACK WndProc(
   HWND hwnd, UINT iMsg, 
   WPARAM wParam, LPARAM lParam
)
{
	if (IMGUI_WNDPROC(hwnd, iMsg, wParam, lParam))
        return TRUE;

	// local function declaration
	void toggleFullScreen(void);
	void resize(int, int);
	void uninitialize(void);

	//code
	switch (iMsg)
	{
		case WM_CREATE:// haa message window create hoychya aadhi haa yeto aani ekdach yeto
			memset(&wpPrev, 0, sizeof(WINDOWPLACEMENT));
			wpPrev.length = sizeof(WINDOWPLACEMENT);
			break;
		case WM_SETFOCUS:
			bActiveWindow = TRUE;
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
				case VK_ESCAPE:// Virtual KeyCode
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
					//full screen
					if (bFullScreen == FALSE)
					{
						toggleFullScreen();
						bFullScreen = TRUE;
					}
					else
					{
						toggleFullScreen();
						bFullScreen = FALSE;
					}

					/*
					
						But "YOU KNOW !" optimised kela pahijhe
						then simple

						toggleFullScreen();
						bFullScreen = !bFullScreen;
					
					*/
					break;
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

	return(DefWindowProc(hwnd, iMsg, wParam, lParam));// 11th API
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
			mi.cbSize	= sizeof(MONITORINFO);

			if (GetWindowPlacement(ghwnd, &wpPrev) && GetMonitorInfo(MonitorFromWindow(ghwnd, MONITORINFOF_PRIMARY), &mi))
			{
				SetWindowLong(ghwnd, GWL_STYLE, dwStyle & ~WS_OVERLAPPEDWINDOW);
				SetWindowPos
				(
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
		SetWindowPos
		(
			ghwnd,
			HWND_TOP,
			0,
			0,
			0,
			0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER | SWP_NOZORDER | SWP_FRAMECHANGED
		);
		ShowCursor(TRUE);
	}
}

static void initDefaultTreeNodes(void)
{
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

int initialize(void)
{
	// code

	//function declarations
	void resize(int, int);

	//variable declarations
	PIXELFORMATDESCRIPTOR pfd;
	int iPixelFormatIndex;

	memset(&pfd, 0, sizeof(PIXELFORMATDESCRIPTOR));

	pfd.nSize		=	sizeof(PIXELFORMATDESCRIPTOR);
	pfd.nVersion	=	1;// Microsoft bola karne ka toh karne ka
	pfd.dwFlags		=	PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	pfd.iPixelType	=	PFD_TYPE_RGBA;
	pfd.cRedBits	=	8;
	pfd.cGreenBits	=	8;
	pfd.cBlueBits	=	8;
	pfd.cAlphaBits	=	8;
	pfd.cDepthBits  =   32;

	ghdc = GetDC(ghwnd);

	if (ghdc == NULL)
	{
		return(-1);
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

	// Enable Depth
	
	glShadeModel(GL_SMOOTH);
	glClearDepth(1.0f);
	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);


	// Choose Screen Clearing Color as blue
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	//WarmUpResize	
	RECT client;
	GetClientRect(ghwnd, &client);
	resize(client.right - client.left, client.bottom - client.top);

	IMGUI_INIT(ghwnd);

	

	initDefaultTreeNodes();
    return 0;
}

void resize(int width, int height)
{
	//code
	if (height <= 0)
		height = 1;// In future ...
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glViewport(0, 0, (GLsizei)width, (GLsizei)height);

	// Perspective Projection (6 params because left , right ,bottom ,top , near , far)
	gluPerspective(45.0f, (GLfloat)width / (GLfloat)height, 0.1f, 100.0f);

}
void render(void)
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Move back enough (-10.0f) and down (-2.0f) so the whole tree fits on screen
    float translate[3] = { 0.0f, -5.0f, -10.0f };
    float scale[3]     = { 1.0f,  1.0f,   1.0f };
    float rotate[3]    = { 0.0f,  0.0f,   0.0f };

  	IMGUI_DISPLAY();

    SwapBuffers(ghdc);
}

void update(void)
{
    static ULONGLONG lastTime = 0;
    ULONGLONG now = GetTickCount64();

    if (lastTime == 0)
    {
        lastTime = now;
        return;
    }

    float dt = (float)(now - lastTime) * 0.001f; // milliseconds -> seconds
    lastTime = now;

    // Clamp dt so minimizing/dragging the window doesn't cause a jump
    if (dt > 0.05f) dt = 0.05f;

    gTreeTime += dt;
}

void uninitialize(void)
{
	IMGUI_UNINIT();

    // Free cached tree mesh arrays
    freeSplineTree();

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