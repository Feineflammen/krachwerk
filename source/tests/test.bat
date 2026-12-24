@echo off
setlocal
cd /d "%~dp0.."
if not exist out mkdir out
cl /nologo /std:c++20 /utf-8 /EHsc /I. tests\audio.cpp /Foout\audio.obj /Feout\audio.exe || exit /b 1
cl /nologo /std:c++20 /utf-8 /EHsc /I. tests\tune.cpp /Foout\tune.obj /Feout\tune.exe || exit /b 1
out\tune.exe || exit /b 1
out\audio.exe || exit /b 1
cl /nologo /std:c++20 /utf-8 /EHsc /I. tests\host.cpp /Foout\host.obj /Feout\host.exe user32.lib || exit /b 1
out\host.exe "out\Krachwerk.vst3\Contents\x86_64-win\Krachwerk.vst3"
