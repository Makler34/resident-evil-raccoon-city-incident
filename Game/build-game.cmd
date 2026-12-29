@echo off
rem Compatibility entry for scripts using the previous target name.
call "%~dp0build.cmd" %*
exit /b %errorlevel%
