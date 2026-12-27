@echo off
rem Buduje kwstool.exe: nagrywanie probek, trening sieci, test, wgrywanie modelu.
rem   build.bat         TCC64 (domyslnie)
rem   build.bat msvc    MSVC /O2 /fp:fast /arch:AVX2 - trening kilka razy szybszy
rem Wspolny kod z firmware: ..\components\kws (cechy, siec, detektor).
setlocal
cd /d "%~dp0"
set "SRC=kwstool.c nn_train.c ..\components\kws\kws_feat.c ..\components\kws\nn.c ..\components\kws\kws_detect.c"
if /i "%~1"=="msvc" goto msvc

where tcc >NUL 2>NUL || if exist "%~dp0..\hostCPU\AddTccPath.bat" call "%~dp0..\hostCPU\AddTccPath.bat"
where tcc >NUL 2>NUL || (echo Nie znalazlem tcc - popraw ..\hostCPU\AddTccPath.bat & exit /b 1)
echo Buduje kwstool.exe (TCC)
tcc -m64 -Wall -o kwstool.exe %SRC% -lws2_32
if errorlevel 1 (echo BLAD budowania & exit /b 1)
echo GOTOWE: kwstool.exe
exit /b 0

:msvc
where cl >NUL 2>NUL && goto cl
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto nomsvc
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto nomsvc
if not exist "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" goto nomsvc
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >NUL
where cl >NUL 2>NUL || goto nomsvc
:cl
echo Buduje kwstool.exe (MSVC, AVX2)
if not exist obj mkdir obj
cl /nologo /O2 /fp:fast /arch:AVX2 /W3 /D_CRT_SECURE_NO_WARNINGS /Foobj\ /Fe:kwstool.exe %SRC% ws2_32.lib
if errorlevel 1 (echo BLAD budowania & exit /b 1)
echo GOTOWE: kwstool.exe (AVX2)
exit /b 0

:nomsvc
echo Nie znalazlem Visual Studio (cl.exe) - uzyj build.bat bez opcji
exit /b 1
