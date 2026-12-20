@echo off
rem Lanceur Windows de PlatformStudio : demarre le serveur local et ouvre l'editeur dans une fenetre d'application.
cd /d "%~dp0"
set PY=
where py >nul 2>nul
if not errorlevel 1 set PY=py -3
if "%PY%"=="" (
  where python >nul 2>nul
  if not errorlevel 1 set PY=python
)
if "%PY%"=="" goto nopython
%PY% studio.py --app
goto end
:nopython
echo Python 3 est requis. Installez-le depuis https://www.python.org/downloads/ (cochez "Add python.exe to PATH"), puis relancez ce fichier.
pause
:end
