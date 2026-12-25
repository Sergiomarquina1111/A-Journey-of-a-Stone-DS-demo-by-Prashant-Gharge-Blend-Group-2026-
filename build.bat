@echo off

if exist bin\OGL.exe del bin\OGL.exe
if exist intermediate\*.obj del intermediate\*.obj
if exist Log.txt del Log.txt

if not exist intermediate mkdir intermediate
if not exist bin mkdir bin

cl.exe /c /EHsc /std:c++17 /TP /I ImGUI ^
    OGL.c ^
    Timer/Timer.c ^
    Spline/SplineRuntime.c ^
    Camera/Camera.c ^
    ImGUI/imgui.cpp ^
    ImGUI/imgui_draw.cpp ^
    ImGUI/imgui_widgets.cpp ^
    ImGUI/imgui_tables.cpp ^
    ImGUI/imgui_impl_opengl2.cpp ^
    ImGUI/imgui_impl_win32.cpp ^
    Editor/SplineEditor.c ^
    Editor/ObjectTranslator.c ^
    Objects/Trees/Tree.c ^
    Objects/Stones/Stone.c ^
    Objects/GrassBlades/GrassBlades.c ^
    /Fo"intermediate\\"

rc.exe OGL.rc

link.exe intermediate\OGL.obj ^
    OGL.res ^
    intermediate\Timer.obj ^
    intermediate\SplineRuntime.obj ^
    intermediate\Camera.obj ^
    intermediate\imgui.obj ^
    intermediate\imgui_draw.obj ^
    intermediate\imgui_widgets.obj ^
    intermediate\imgui_tables.obj ^
    intermediate\imgui_impl_opengl2.obj ^
    intermediate\imgui_impl_win32.obj ^
    intermediate\SplineEditor.obj ^
    intermediate\ObjectTranslator.obj ^
    intermediate\Tree.obj ^
    intermediate\Stone.obj ^
    intermediate\GrassBlades.obj ^
    User32.lib GDI32.lib OpenGL32.lib Glu32.lib ^
    /SUBSYSTEM:WINDOWS /OUT:bin\OGL2.exe

bin\OGL2.exe