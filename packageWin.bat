@echo off
if exist Sandbox rd /S /Q Sandbox
if exist Sandbox_Win64.zip del /Q Sandbox_Win64.zip
if exist build rd /S /Q build

cmake -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DRELEASE_TYPE="Alpha" -DSTATIC_RUNTIME=ON -DBUNDLE_DEPS=ON || exit /b 1
cmake --build build --parallel || exit /b 1

mkdir Sandbox
xcopy /e /i /y /q assets Sandbox\assets\ || exit /b 1
copy build\sandbox.exe Sandbox\ || exit /b 1

powershell -NoProfile -Command "Compress-Archive -Path Sandbox -DestinationPath Sandbox_Win64.zip -Force" || exit /b 1
rd /S /Q Sandbox