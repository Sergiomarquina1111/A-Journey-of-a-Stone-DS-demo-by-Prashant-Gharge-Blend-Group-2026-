cl.exe /c /EHsc /I../ImGUI ObjectTestor.cpp ./GrassBlades/GrassBlades.c
cl.exe /c /EHsc /TP /I../ImGUI ./Trees/Tree.c
cl.exe /c /EHsc /I../ImGUI ../ImGUI/imgui.cpp ../ImGUI/imgui_draw.cpp ../ImGUI/imgui_tables.cpp ../ImGUI/imgui_widgets.cpp ../ImGUI/imgui_impl_win32.cpp ../ImGUI/imgui_impl_opengl2.cpp

rc.exe OGL.rc

link.exe ObjectTestor.obj GrassBlades.obj Tree.obj imgui.obj imgui_draw.obj imgui_tables.obj imgui_widgets.obj imgui_impl_win32.obj imgui_impl_opengl2.obj OGL.res User32.lib GDI32.lib opengl32.lib glu32.lib /SUBSYSTEM:WINDOWS /OUT:OGL.exe

OGL.exe