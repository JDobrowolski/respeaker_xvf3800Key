@echo off
rem znajdz.exe - TCC 64 bit. Cechy, siec i detektor z respeaker_xvf3800Key\components\kws
setlocal
cd /d "%~dp0"
set TCC=tcc
where tcc >nul 2>nul || set TCC=e:\Projects\C\Tcc28\win32\tcc.exe
set K=..\..\respeaker_xvf3800Key\components\kws
"%TCC%" -m64 -Wall -O2 -I%K% -o znajdz.exe znajdz.c %K%\kws_feat.c %K%\nn.c %K%\kws_detect.c
if errorlevel 1 exit /b 1
echo OK: znajdz.exe
