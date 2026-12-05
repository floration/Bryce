@echo off
rem Headless self-test (dev builds): crafts every recipe, runs every process, places, uses and breaks every block,
rem uses every item, the pottery study loop, save and reload. No window or graphics card needed.
rem The report is selftest_report.txt next to the exe. Options: -only catalog^|craft^|process^|blocks^|items^|research^|save
cd /d "%~dp0.."
start "" /wait build\Bryce.exe -selftest %*
findstr /b "FAIL CRASH HANG" build\selftest_report.txt
findstr /b /c:"==" /c:"failures" build\selftest_report.txt
