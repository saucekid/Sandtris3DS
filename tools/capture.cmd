@echo off
rem Builds and runs tools\capture.cpp for the art preview, from the 3ds folder. tests\build.cmd must have run once.
call build\host\env.cmd
if not exist build\cap mkdir build\cap
cl /nologo /std:c++20 /O2 /EHsc /Fobuild\cap\ /Febuild\cap\capture.exe tools\capture.cpp core\board.cpp core\bot.cpp || exit /b 1
start /b "" build\cap\capture.exe solo build\cap\solo.bin
build\cap\capture.exe versus build\cap\versus.bin
