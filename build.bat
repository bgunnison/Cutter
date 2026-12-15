@echo off
setlocal
set "ROOT=%~dp0"
if "%VST3_SDK_ROOT%"=="" (
  echo Set VST3_SDK_ROOT to your Steinberg VST3 SDK checkout.
  exit /b 1
)
cmake -S "%ROOT%vst3" -B "%ROOT%build" -A x64
if errorlevel 1 exit /b 1
cmake --build "%ROOT%build" --config Debug --parallel
if errorlevel 1 exit /b 1
ctest --test-dir "%ROOT%build" -C Debug --output-on-failure
if errorlevel 1 exit /b 1
cmake --build "%ROOT%build" --config Release --parallel
if errorlevel 1 exit /b 1
ctest --test-dir "%ROOT%build" -C Release --output-on-failure
if errorlevel 1 exit /b 1
exit /b 0
