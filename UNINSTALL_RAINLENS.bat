@echo off
setlocal EnableExtensions DisableDelayedExpansion
title Remove Rain Lens
set "HERE=%~dp0"
set "N=0"
set "RUN="
if not exist "%HERE%files\RainLens.asi" (
  echo Please extract the whole zip first, then run this again.
  goto stop
)
for %%P in (larp.exe larp-znver5.exe larp-launcher.exe hustler.exe voxmod_game.exe tequila.exe tequila-launcher.exe LarpSandwich.exe vodka.exe vodka-launcher.exe vodka-continued.exe darner.exe darner-native.exe Suspect-Launcher.exe suspect-native.exe rinphetamin.exe rinphetamin-native.exe rinphetamin-launcher.exe game_scarlett_master.exe) do call :isrun "%%P"
if defined RUN goto running
if not "%~1"=="" call :try "%~1"
if not "%~1"=="" call :try "%~1\mods"
call :try "%HERE%..\mods"
call :try "%HERE%..\..\mods"
call :try "%HERE%.."
if not "%N%"=="0" goto pick
echo Looking for the game, please wait...
call :two "%LOCALAPPDATA%"
for %%u in (Desktop Downloads Documents) do call :three "%USERPROFILE%\%%u"
for %%D in (C D E F G H I J K L M N O P Q R S T U V W X Y Z) do call :drive "%%D:"
:pick
if "%N%"=="0" goto manual
echo.
for /l %%i in (1,1,%N%) do call echo   %%i. %%M%%i%%
echo.
if "%N%"=="1" ( set "K=1" & goto chosen )
set "K="
set /p "K=Type a number and press Enter: "
if not defined K goto stop
set "OK="
for /l %%i in (1,1,%N%) do if "%K%"=="%%i" set "OK=1"
if not defined OK ( echo No such number. & goto pick )
:chosen
call set "M=%%M%K%%%"
goto work
:manual
echo.
echo No game with ViceHook found. Rain Lens needs ViceHook, install it first.
echo ViceHook: https://github.com/0x000NULL/vicehook/releases
echo.
echo If you have it: drag the game's mods folder onto this bat file.
goto stop
:running
echo Close the game and its launcher, then run this again.
goto stop
:work
set "B=%M%\RainLens_backup"
set "SH="
for %%S in ("%M%\..\native\reshade-shaders\Shaders" "%M%\..\reshade-shaders\Shaders" "%M%\..\bin\reshade-shaders\Shaders") do if not defined SH if exist "%%~fS\ReShade.fxh" set "SH=%%~fS"
echo Selected: %M%
echo.
echo   1. Remove Rain Lens, keep the settings
echo   2. Go back to the previous Rain Lens
echo.
set "C="
set /p "C=Type 1 or 2 and press Enter: "
if "%C%"=="1" goto remove
if "%C%"=="2" goto back
echo Nothing was changed.
goto stop
:remove
if exist "%M%\RainLens.asi" del /q "%M%\RainLens.asi"
if exist "%M%\RainLens.log" del /q "%M%\RainLens.log"
if defined SH if exist "%SH%\RainLens.fx" del /q "%SH%\RainLens.fx"
if exist "%M%\RainLens.asi" ( echo ERROR: could not remove it. & goto stop )
if exist "%B%\installed.txt" del /q "%B%\installed.txt"
echo DONE, Rain Lens is removed.
goto stop
:back
if not exist "%B%\RainLens.asi.bak" ( echo No previous version was saved. & goto stop )
copy /y "%B%\RainLens.asi.bak" "%M%\RainLens.asi" >nul
if errorlevel 1 ( echo ERROR: could not copy. & goto stop )
if exist "%B%\RainLens.ini.bak" copy /y "%B%\RainLens.ini.bak" "%M%\RainLens.ini" >nul
if exist "%B%\installed.txt" del /q "%B%\installed.txt"
echo DONE, the previous version is back.
goto stop

:stop
echo.
pause
exit /b
:drive
pushd "%~1\" 2>nul
if errorlevel 1 exit /b
if /i "%~1"=="%SystemDrive%" (
  for /d %%a in (*) do if /i not "%~1\%%a"=="%SystemRoot%" call :two "%~1\%%a"
) else (
  for /d %%a in (*) do call :three "%~1\%%a"
)
popd
exit /b
:three
call :two "%~1"
pushd "%~1\" 2>nul
if errorlevel 1 exit /b
for /d %%b in (*) do call :two "%~1\%%b"
popd
exit /b
:two
call :try "%~1\mods"
pushd "%~1\" 2>nul
if errorlevel 1 exit /b
for /d %%c in (*) do if exist "%~1\%%c\mods" call :try "%~1\%%c\mods"
popd
exit /b
:try
if not exist "%~f1\" exit /b
if not exist "%~f1\ViceHook.dll" if not exist "%~f1\..\ViceHook.dll" if not exist "%~f1\Kerosene.asi" if not exist "%~f1\MTVI.asi" if not exist "%~f1\RainLens.asi" exit /b
set "DUP="
for /l %%i in (1,1,%N%) do call :same "%~f1" %%i
if defined DUP exit /b
set /a N+=1
set "M%N%=%~f1"
exit /b
:same
call set "Q=%%M%2%%"
if /i "%Q%"=="%~1" set "DUP=1"
exit /b
:isrun
tasklist /fi "imagename eq %~1" 2>nul | findstr /i /c:"%~1" >nul
if not errorlevel 1 set "RUN=1"
exit /b
