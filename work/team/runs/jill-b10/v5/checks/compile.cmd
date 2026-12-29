@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
if not exist "%~1\src\main.cpp" exit /b 2
if exist "%~2" exit /b 3
cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /guard:cf /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /I"%~1\src" /Fo"probe.obj" probe.cpp user32.lib gdi32.lib gdiplus.lib winmm.lib xinput9_1_0.lib shell32.lib ole32.lib uuid.lib windowscodecs.lib bcrypt.lib /link /STACK:33554432 /SUBSYSTEM:CONSOLE /DYNAMICBASE /NXCOMPAT /guard:cf /OUT:probe.exe
if errorlevel 1 exit /b 4
probe.exe "%~1" "%~2"
exit /b %errorlevel%
