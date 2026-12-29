@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
rc.exe /nologo /fo "%TEMP%\rcjill-launch.res" launch.rc || exit /b 1
cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /guard:cf /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /c /Fo"%TEMP%\rcjill-play.obj" ..\src\main.cpp || exit /b 1
cl.exe /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /guard:cf /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 main.cpp "%TEMP%\rcjill-play.obj" winmm.lib windowscodecs.lib bcrypt.lib /Fo"%TEMP%\rcjill-launch.obj" "%TEMP%\rcjill-launch.res" user32.lib gdi32.lib gdiplus.lib xinput9_1_0.lib shell32.lib ole32.lib uuid.lib /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /guard:cf /OUT:"..\Raccoon City.exe"
if errorlevel 1 exit /b 1
dumpbin.exe /nologo /DEPENDENTS "..\Raccoon City.exe"
