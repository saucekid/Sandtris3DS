@echo off
rem PC tests with MSVC: tests\build.cmd, run from the 3ds folder. The compiler's environment is kept between runs.
if not exist build\host mkdir build\host
if not exist build\host\env.cmd (
  call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
  call :keep
)
call build\host\env.cmd
cl /nologo /MP /std:c++20 /O2 /EHsc /W4 /wd4244 /wd4267 /wd4100 /wd4805 /D_CRT_SECURE_NO_WARNINGS /Fobuild\host\ /Febuild\host\test_core.exe tests\test_core.cpp core\board.cpp core\bot.cpp core\boss.cpp core\crack.cpp core\stream.cpp core\session.cpp
exit /b %errorlevel%
:keep
(echo @set "INCLUDE=%INCLUDE%"
echo @set "LIB=%LIB%"
echo @set "PATH=%PATH%") > build\host\env.cmd
exit /b 0
