@echo off
rem uso: run.bat <carpeta de trabajo del banco del companion (tests\pcweb_host\run.bat), ya pasado una vez: usa su servidor.exe y su carpeta compartida>
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set A=%~dp0
cd /d %1
cl /nologo /O2 /EHsc /std:c++17 /wd4996 /wd4244 /wd4267 /utf-8 /DESP32_S3_LCD169 /I"%A%stub" /I"%A%..\.." "%A%prueba.cpp" /Fe:prueba_s3.exe >cl_s3.log 2>&1 || (type cl_s3.log & exit /b 1)
.\prueba_s3.exe compartida sin || exit /b 1
start /b "" .\servidor.exe compartida
ping -n 2 127.0.0.1 >nul
.\prueba_s3.exe compartida con
set E=%ERRORLEVEL%
taskkill /f /im servidor.exe >nul
exit /b %E%
