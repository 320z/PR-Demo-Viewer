@echo off
rem Builds the viewer's engine (BF2.exe and its DLLs) into out\build\viewer-x86\bin_client.
rem
rem   app\build_engine.cmd [targets...]
rem
rem Needs Visual Studio 2022 or newer with the C++ x86 tools, CMake 3.21 and Ninja (docs\building.md).
rem JOBS sets how many files compile at once; without it Ninja decides.
setlocal
cd /d "%~dp0.."
call Code\Build\vsdevcmd.cmd x86
if errorlevel 1 (echo Visual Studio x86 environment failed & exit /b 1)
rem Ninja reads the headers each file includes in the compiler's messages: one language, one code page.
set VSLANG=1033
chcp 850 >nul

rem The game's own Python 2.3.4, once.
set "PYOUT=Code\BF2\External\python-embedded\OBJ\python\release"
if not exist "%PYOUT%\dice_py.dll" (
  cmd /c Code\Build\python\build_python.cmd x86
  if errorlevel 1 (echo Python build failed & exit /b 1)
)

rem The Reconstruction build type passes no optimisation flag, and neither do the plugins' own build
rem scripts: the first takes them here, cl adds CL to every call of the second.
set "OPT=/O2 /Ob2 /Oy-"
set "CL=/O2 /Oy-"
if not exist out\build\viewer-x86\CMakeCache.txt (
  cmake -S . -B out/build/viewer-x86 -G Ninja -DCMAKE_BUILD_TYPE=Reconstruction "-DCMAKE_CXX_FLAGS_RECONSTRUCTION=%OPT%" "-DCMAKE_C_FLAGS_RECONSTRUCTION=%OPT%"
  if errorlevel 1 (echo configure failed & exit /b 1)
)
set "TARGETS=%*"
if "%TARGETS%"=="" set "TARGETS=bf2_client bf2_client_plugins"
set "PARALLEL="
if not "%JOBS%"=="" set "PARALLEL=-j %JOBS%"
cmake --build out/build/viewer-x86 --target %TARGETS% %PARALLEL%
exit /b %errorlevel%
