@echo off
chcp 65001 >nul
cd /d "%~dp0.."
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
echo [build] start > build-cl\build.log
cl /nologo /std:c++20 /EHsc /utf-8 /MD /W3 /I include /I src /I C:\cg\include ^
   src\main.cpp src\camera\*.cpp src\renderer\*.cpp src\resource\*.cpp src\interaction\*.cpp C:\cg\src\glad.c ^
   /Fo:build-cl\ /Fe:build-cl\Church-of-hopper.exe ^
   /link /LIBPATH:C:\cg\lib\lib-vc2022 glfw3.lib opengl32.lib user32.lib gdi32.lib shell32.lib >> build-cl\build.log 2>&1
echo [build] exit %ERRORLEVEL% >> build-cl\build.log
if not exist build-cl\Church-of-hopper.exe goto :eof
build-cl\Church-of-hopper.exe > build-cl\run.log 2>&1
echo [run] exit %ERRORLEVEL% >> build-cl\run.log
