@echo off
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul
title Winter Fireworks - 一键编译烧录

set "PROJ=%~dp0"
if "%PROJ:~-1%"=="\" set "PROJ=%PROJ:~0,-1%"
set "TOOLS=%LOCALAPPDATA%\WinterFireworks\tools"
set "CLI=%TOOLS%\arduino-cli.exe"
set "CFG=%LOCALAPPDATA%\WinterFireworks\arduino-cli.yaml"
set "LOGDIR=%PROJ%\logs"
if not exist "%LOGDIR%" mkdir "%LOGDIR%"

echo.
echo ============================================================
echo   Winter Fireworks  -  ESP32-C6-LCD-1.3  一键烧录
echo ============================================================
echo   项目目录: %PROJ%
echo.

echo [1/5] 检查开发环境（arduino-cli / ESP32 核心 / Arduino_GFX）...
powershell -NoProfile -ExecutionPolicy Bypass -File "%PROJ%\scripts\setup.ps1" -ToolsDir "%TOOLS%" -ConfigFile "%CFG%"
if errorlevel 1 goto :fail

echo.
echo [2/5] 检测串口...
powershell -NoProfile -ExecutionPolicy Bypass -File "%PROJ%\scripts\select_port.ps1" -Cli "%CLI%" -ConfigFile "%CFG%" -OutFile "%LOGDIR%\selected_port.txt"
if errorlevel 1 goto :noport
set /p PORT=<%LOGDIR%\selected_port.txt
echo       使用端口: %PORT%

echo.
echo [3/5] 编译固件（ESP32-C6 Dev Module）...
rem Drop stale build cache so deleted source files (e.g. old snowman.cpp)
rem cannot linger and break the rebuild. This only triggers when upgrading
rem from the previous version; later runs keep the incremental cache.
if exist "%PROJ%\build\sketch\src\snowman.cpp" rmdir /S /Q "%PROJ%\build"
if exist "%PROJ%\build\sketch" rmdir /S /Q "%PROJ%\build\sketch"
"%CLI%" --config-file "%CFG%" compile --fqbn esp32:esp32:esp32c6 --library "%PROJ%\libraries\Arduino_GFX" --build-path "%PROJ%\build" "%PROJ%" > "%LOGDIR%\compile.log" 2>&1
if errorlevel 1 (
  echo       编译失败，关键输出如下：
  echo ------------------------------------------------------------
  type "%LOGDIR%\compile.log"
  echo ------------------------------------------------------------
  echo       完整日志: %LOGDIR%\compile.log
  goto :fail
)
echo       编译成功。

echo.
echo [4/5] 烧录到 %PORT% （不做全片擦除，保留其他 Flash 区域）...
"%CLI%" --config-file "%CFG%" upload --fqbn esp32:esp32:esp32c6 -p %PORT% "%PROJ%" > "%LOGDIR%\upload.log" 2>&1
if errorlevel 1 (
  echo       烧录失败，关键输出如下：
  echo ------------------------------------------------------------
  type "%LOGDIR%\upload.log"
  echo ------------------------------------------------------------
  echo       完整日志: %LOGDIR%\upload.log
  echo.
  echo       若一直停在 "Connecting..."，请按住板上 BOOT 键，
  echo       保持按住后重新插上 USB（或按一下 RESET），再重试本脚本。
  goto :fail
)
echo       烧录成功。

echo.
echo [5/5] 完成。开发板将自动重启并进入星空烟火动画。
echo       如屏幕未变化，请按一次 RESET。
echo       串口监视器: 115200 baud（发送 S 触发跨年烟火，M 触发巨型金色瀑布）。
echo.
pause
exit /b 0

:noport
echo.
echo   未找到串口，已停止。请按上文提示进入下载模式后重试。
echo.
pause
exit /b 2

:fail
echo.
echo   操作未完成。窗口保持打开以便查看错误信息。
echo.
pause
exit /b 1
