@echo off
rem The puzzle maker (tools\puzzles.cpp) with MSVC, from the 3ds folder. tests\build.cmd has to have run once.
if not exist build\host\puz mkdir build\host\puz
call build\host\env.cmd
cl /nologo /std:c++20 /O2 /GL /arch:AVX2 /EHsc /W4 /wd4244 /wd4267 /wd4100 /wd4805 /D_CRT_SECURE_NO_WARNINGS /Fobuild\host\puz\ /Febuild\host\puzzles.exe tools\puzzles.cpp core\board.cpp
