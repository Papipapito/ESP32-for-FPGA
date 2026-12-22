@echo off
rem uso: run.bat <carpeta de trabajo del banco del companion (tests\pcweb_host\run.bat), ya pasado una vez: usa su servidor.exe y su carpeta compartida> [c6]
setlocal
set MODO=/DESP32_S3_LCD169
set EXE=prueba_s3.exe
if "%2"=="c6" set MODO=
if "%2"=="c6" set EXE=prueba_c6.exe
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set A=%~dp0
cd /d %1
cl /nologo /O2 /EHsc /std:c++17 /wd4996 /wd4244 /wd4267 /utf-8 %MODO% /I"%A%stub" /I"%A%..\.." "%A%prueba.cpp" /Fe:%EXE% >cl_s3.log 2>&1 || (type cl_s3.log & exit /b 1)
.\%EXE% compartida sin || exit /b 1
start /b "" .\servidor.exe compartida
ping -n 2 127.0.0.1 >nul
.\%EXE% compartida con
set E=%ERRORLEVEL%
if "%2"=="c6" if "%E%"=="0" .\%EXE% compartida lento
if errorlevel 1 set E=1
taskkill /f /im servidor.exe >nul
exit /b %E%
