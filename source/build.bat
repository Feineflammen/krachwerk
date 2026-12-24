@echo off
setlocal
cd /d "%~dp0"
set DEST=out\Krachwerk.vst3\Contents\x86_64-win
if not exist "%DEST%" mkdir "%DEST%"
rc /nologo /fo out\asset.res asset.rc || exit /b 1
cl /nologo /utf-8 /std:c++20 /EHsc /permissive- /O2 /MT /LD /I. /Foout\ plugin.cpp out\asset.res /link /OUT:"%DEST%\Krachwerk.vst3" gdiplus.lib ole32.lib user32.lib gdi32.lib comdlg32.lib winmm.lib || exit /b 1
