@echo off
rem THE LAST SWEEP: zabalí hru pro Windows a udělá z ní ZIP, který stačí poslat a na jiném PC rozbalit a spustit MyProject.exe.
rem Spuštění: dvojklik (editor musí být zavřený). Výsledek: Build\TheLastSweep.zip vedle projektu.
setlocal
set UE=C:\Program Files\Epic Games\UE_5.8
set PROJ=%~dp0..\MyProject.uproject
set OUT=%~dp0..\Build
if exist "%OUT%" rmdir /s /q "%OUT%"
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJ%" -noP4 -platform=Win64 -clientconfig=Shipping ^
  -build -cook -stage -pak -prereqs -archive -archivedirectory="%OUT%" -unattended -utf8output
if errorlevel 1 ( echo. & echo BALENI SELHALO, chyba je vyse. & pause & exit /b 1 )
powershell -NoProfile -Command "Rename-Item '%OUT%\Windows' 'TheLastSweep'; Compress-Archive -Path '%OUT%\TheLastSweep' -DestinationPath '%OUT%\TheLastSweep.zip' -Force"
echo.
echo HOTOVO: %OUT%\TheLastSweep.zip  (na jinem PC rozbalit a spustit TheLastSweep\MyProject.exe)
pause
