@echo off
cd /d "%~dp0"
cmake -B build -A x64 || goto :error
cmake --build build --config Release --parallel || goto :error
echo.
echo VST3 creado en build\ModeTrackComp_artefacts\Release\VST3
pause
exit /b 0
:error
echo Error de compilacion. Revisa los mensajes anteriores.
pause
exit /b 1
