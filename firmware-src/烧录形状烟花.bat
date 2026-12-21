@echo off
chcp 65001 >nul
setlocal EnableExtensions
cd /d "%~dp0"

rem 必须用 4MB merged 完整镜像：.ino.bin 只是 app 分区，写到 0x0 会毁掉 bootloader 导致黑屏
set "FW=%~dp0firmware_drain_fix_merged.bin"
set "ESP=%~dp0..\WinterFireworks_离线秒烧包\tools\esptool.exe"
set "EXPECT=FE50039FE88CDDC23AC983C9E3B1B992541355B927F4E3D6CF9E4B269147BE5C"

echo ============================================================
echo   Winter Fireworks - 形状烟花固件烧录（4MB 完整镜像）
echo ============================================================
echo.

if not exist "%FW%" (
  echo [错误] 缺少固件文件：%FW%
  goto :end
)
if not exist "%ESP%" (
  echo [错误] 缺少烧录工具：%ESP%
  goto :end
)

if "%~1"=="" (
  echo 用法：烧录形状烟花.bat COM5
  echo.
  echo 当前串口：
  powershell -NoProfile -Command "Get-PnpDevice -Class Ports -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FriendlyName"
  echo.
  echo 若一直停在 Connecting...，请按住板上 BOOT 键再插 USB。
  goto :end
)

echo [1/3] 校验固件 SHA-256 ...
for /f "delims=" %%H in ('powershell -NoProfile -Command "(Get-FileHash -Algorithm SHA256 -LiteralPath '%FW%').Hash"') do set "ACTUAL=%%H"
if /I not "%ACTUAL%"=="%EXPECT%" (
  echo [错误] 固件校验失败，期望 %EXPECT%
  echo        实际 %ACTUAL%
  goto :end
)
echo       校验通过。

echo [2/3] 识别芯片 ...
"%ESP%" --chip esp32c6 --port %1 --baud 115200 --connect-attempts 3 read_mac
if errorlevel 1 (
  echo [错误] 无法连接 %1。检查端口占用，或按住 BOOT 键再插 USB。
  goto :end
)

echo [3/3] 写入 4MB 完整镜像到 0x0（含 bootloader / 分区表 / app）...
"%ESP%" --chip esp32c6 --port %1 --baud 115200 --connect-attempts 3 --after hard_reset write_flash --flash_mode dio --flash_freq 80m --flash_size 4MB 0x0 "%FW%"
if errorlevel 1 (
  echo [错误] 烧录失败。
  goto :end
)

echo.
echo 完成。板子会自动重启，形状烟花按 2.5-4.5 秒间隔随机出现。
echo 串口 115200；发送 S 触发跨年烟火，M 触发巨型瀑布。

:end
echo.
pause
endlocal
