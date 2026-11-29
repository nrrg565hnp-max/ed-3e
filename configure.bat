@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (echo vcvars failed & exit /b 1)
cd /d D:\dx-mod
cmake -S . -B build -G Ninja ^
  -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
  -DGIT_COMMIT_HASH=0706e014d ^
  -DBUILD_TESTING=OFF ^
  -DBUILD_ASSETS_MPQ=OFF ^
  -DBUILD_MOD_MPQS=OFF ^
  -DDISCORD_INTEGRATION=OFF ^
  -DSCREEN_READER_INTEGRATION=ON
exit /b %errorlevel%
