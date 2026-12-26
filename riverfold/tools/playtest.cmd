@echo off
rem Plays the acceptance tests in the real game. Reports and pictures go to the screenshots folder.
cd /d "%~dp0.."
start "" build\bin\riverfold.exe playthrough limits screenshots\limits
start "" /wait build\bin\riverfold.exe playthrough draw screenshots\draw
:wait
findstr /b /c:"All checks" /c:"FAIL" screenshots\limits\report-limits.txt >nul 2>&1 || (ping -n 2 127.0.0.1 >nul & goto wait)
start "" /wait build\bin\riverfold.exe playthrough speed screenshots\speed
start "" /wait build\bin\riverfold.exe playthrough earn screenshots\earn
start "" /wait build\bin\riverfold.exe playthrough slope screenshots\slope
start "" /wait build\bin\riverfold.exe playthrough rails screenshots\rails
start "" /wait build\bin\riverfold.exe playthrough size screenshots\size
type screenshots\earn\report-earn.txt screenshots\slope\report-slope.txt screenshots\rails\report-rails.txt screenshots\size\report-size.txt screenshots\draw\report-draw.txt screenshots\limits\report-limits.txt screenshots\speed\report-speed.txt
