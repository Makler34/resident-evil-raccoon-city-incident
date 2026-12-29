@echo off
setlocal
cd /d "%~dp0"
if /I "%~1"=="--import" (
  python -B tools\scenes.py || exit /b 1
  python -B tools\room_order.py || exit /b 1
  python -B tools\items.py || exit /b 1
  python -B tools\classic.py || exit /b 1
  python -B tools\build_actors.py || exit /b 1
  python -B tools\practice.py || exit /b 1
  python -B tools\cerberus_actors.py || exit /b 1
  rem RE2 palettes require the two local PS1 captures. Keep the checked
  rem packs when rebuilding a distribution without those research files.
  if exist "..\research\leon-147600.z" if exist "..\research\claire-190750.z" (
    python -B tools\cerberus_drops.py || exit /b 1
    python -B tools\cerberus_fx.py || exit /b 1
  )
  python -B tools\details.py || exit /b 1
  python -B tools\tracks.py || exit /b 1
  python -B tools\media.py || exit /b 1
  python -B tools\dialogue.py || exit /b 1
  rem The full effects import includes the street cues.
  python -B tools\effects.py || exit /b 1
  python -B tools\effects.py --cerberus || exit /b 1
  python -B tools\props.py || exit /b 1
  python -B tools\stage.py || exit /b 1
  python -B tools\smoke.py || exit /b 1
  python -B tools\spray.py || exit /b 1
  python -B tools\barrel_fx.py || exit /b 1
  python -B tools\combat.py || exit /b 1
  python -B tools\primitive_counts.py || exit /b 1
  python -B tools\room_audio.py || exit /b 1
  python -B tools\barrels.py || exit /b 1
  call tools\opening.cmd || exit /b 1
)
rem The approved climb tables and alternate R115 waves are supplied assets.
for %%F in (rooms.pack classic.pack cerberus-actors.pack cerberus-drops.pack cerberus-fx.pack cerberus-up.tsv cerberus-down.tsv) do (
  call :require "data\%%F" || exit /b 2
)
for %%F in (0 1 2 3 4 5 6 7 8 9 10 11 alt-3 alt-11) do (
  call :require "data\fx\cerberus-%%F.wav" || exit /b 2
)
for %%F in (3 4 5) do (
  call :require "data\fx\street-%%F.wav" || exit /b 2
)
call :require "codecs\libwebpdecoder-3.dll" || exit /b 3
call launcher\build.cmd || exit /b 1
exit /b 0

:require
if exist "%~1" if not "%~z1"=="0" exit /b 0
echo Missing or empty file: "%~1" 1>&2
exit /b 1
