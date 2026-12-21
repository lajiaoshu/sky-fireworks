param(
    [string]$Port = "",
    [switch]$Auto
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Esptool = Join-Path $PSScriptRoot "esptool.exe"
$FlashBytes = 4194304

# 每个角度：文件名、SHA-256、屏幕方向说明
$FirmwareMap = @{
    '0'   = @{ File = 'fireworks_0.bin';   Hash = '62E9FC4B8ED69DB772047869EE1C0A8A1C4A2B4F15805986291F3C445E8CACFF';   Label = '原版方向（不旋转，0 度）' }
    '90'  = @{ File = 'fireworks_90.bin';  Hash = '71F2E1AB47BDD2B1074B3D2D9950A0F12EF7247B134A76297F96C1889C5CE7B4';  Label = '相对原版顺时针旋转 90 度' }
    '180' = @{ File = 'fireworks_180.bin'; Hash = '8364403827C36CB39D955665856D1B76D491297B283A7E1A849F3CFF989C9647'; Label = '相对原版顺时针旋转 180 度' }
    '270' = @{ File = 'fireworks_270.bin'; Hash = 'B9F3A451312D5E1F18B49FAD977F36FCED52E7FC5658B9ED52A7AC6C9C310197'; Label = '相对原版顺时针旋转 270 度（等效逆时针 90 度）' }
}

$script:TranscriptStarted = $false
$script:EraseAttempted = $false
$script:EraseCompleted = $false
$script:WriteSucceeded = $false
$script:LastWriteError = ""
$script:Port = ""
$script:Firmware = ""
$script:Choice = ""

function Invoke-EspTool {
    param([string[]]$Arguments)
    & $script:Esptool @Arguments
    $Code = $LASTEXITCODE
    if ($Code -ne 0) {
        throw "烧录工具返回错误，退出码：$Code"
    }
}

function Wait-IfInteractive {
    if (-not $script:Auto) {
        Read-Host "按回车关闭窗口" | Out-Null
    }
}

function Test-Device {
    Write-Host "正在识别芯片……" -ForegroundColor Cyan
    Invoke-EspTool -Arguments @(
        "--chip", "esp32c6", "--port", $script:Port,
        "--baud", "115200", "--connect-attempts", "3", "read_mac"
    )

    Write-Host "正在确认 Flash 容量……" -ForegroundColor Cyan
    $Info = & $script:Esptool `
        --chip esp32c6 --port $script:Port --baud 115200 `
        --connect-attempts 3 flash_id 2>&1
    $Code = $LASTEXITCODE
    $Info | ForEach-Object { Write-Host "$_" }
    if ($Code -ne 0) {
        throw "无法读取 Flash 信息，退出码：$Code"
    }
    $InfoText = $Info -join "`n"
    if ($InfoText -notmatch "Detected flash size:\s*4MB") {
        throw "未确认到 4 MB Flash，已停止。本固件仅适用于微雪 ESP32-C6-LCD-1.3（4 MB Flash）。"
    }
}

function Erase-FlashWithRetry {
    for ($Attempt = 1; $Attempt -le 3; $Attempt++) {
        $script:EraseAttempted = $true
        Write-Host ("正在擦除整片 Flash，第 {0}/3 次尝试……" -f $Attempt) -ForegroundColor Cyan
        try {
            Invoke-EspTool -Arguments @(
                "--chip", "esp32c6", "--port", $script:Port,
                "--baud", "115200", "--connect-attempts", "3",
                "--after", "hard_reset", "erase_flash"
            )
            $script:EraseCompleted = $true
            Write-Host "Flash 擦除完成。" -ForegroundColor Green
            return
        } catch {
            $Message = $_.Exception.Message
            Write-Warning "本次擦除未完成：$Message"
            if ($Attempt -lt 3) {
                Start-Sleep -Seconds 2
            } else {
                throw "Flash 擦除未完成：$Message"
            }
        }
    }
}

function Invoke-WriteOnce {
    param(
        [switch]$NoStub,
        [switch]$Manual
    )
    $Arguments = @(
        "--chip", "esp32c6", "--port", $script:Port,
        "--baud", "115200", "--connect-attempts", "3"
    )
    if ($Manual) {
        $Arguments += @("--before", "no_reset")
    }
    if ($NoStub) {
        $Arguments += "--no-stub"
    }
    $Arguments += @(
        "--after", "hard_reset", "write_flash",
        "--flash_mode", "dio", "--flash_freq", "80m", "--flash_size", "4MB",
        "0x0", $script:Firmware
    )
    Invoke-EspTool -Arguments $Arguments
}

function Write-FirmwareWithRetry {
    param(
        [int]$MaxAttempts,
        [switch]$NoStub,
        [switch]$Manual
    )
    $Mode = if ($Manual) {
        "手动下载模式＋no-stub"
    } elseif ($NoStub) {
        "兼容模式 no-stub"
    } else {
        "标准模式"
    }

    for ($Attempt = 1; $Attempt -le $MaxAttempts; $Attempt++) {
        Write-Host ("写入固件（{0}），第 {1}/{2} 次尝试……" -f `
            $Mode, $Attempt, $MaxAttempts) -ForegroundColor Cyan
        try {
            Invoke-WriteOnce -NoStub:$NoStub -Manual:$Manual
            $script:WriteSucceeded = $true
            return
        } catch {
            $script:LastWriteError = $_.Exception.Message
            Write-Warning "本次写入未完成：$($script:LastWriteError)"
            if ($Attempt -lt $MaxAttempts) {
                Start-Sleep -Seconds 2
            }
        }
    }
}

try {
    if (-not (Test-Path $Esptool)) {
        throw "缺少烧录工具 tools\esptool.exe，请完整解压压缩包后再运行。"
    }
    foreach ($deg in @('0','90','180','270')) {
        $fp = Join-Path $Root ("firmware\" + $FirmwareMap[$deg].File)
        if (-not (Test-Path $fp)) {
            throw "缺少固件文件 $($FirmwareMap[$deg].File)，请完整解压压缩包后再运行。"
        }
        if ((Get-Item $fp).Length -ne $FlashBytes) {
            throw "固件 $($FirmwareMap[$deg].File) 大小不是完整 4 MB，请重新下载并完整解压。"
        }
    }

    $LogDir = Join-Path $Root "logs"
    New-Item -ItemType Directory -Path $LogDir -Force | Out-Null
    $LogTimestamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $LogFile = Join-Path $LogDir "flash-$LogTimestamp.log"
    Start-Transcript -Path $LogFile -Force | Out-Null
    $script:TranscriptStarted = $true

    Write-Host ""
    Write-Host "============================================================" -ForegroundColor Cyan
    Write-Host "        Winter Fireworks - ESP32-C6-LCD-1.3 离线一键烧录" -ForegroundColor Cyan
    Write-Host "============================================================" -ForegroundColor Cyan
    Write-Host "适用硬件：微雪 ESP32-C6-LCD-1.3（ESP32-C6，4 MB Flash）"
    Write-Host "本程序内置固件，无需联网、无需安装 Arduino 或 Python。"
    Write-Host "详细日志：$LogFile"
    Write-Host ""

    # ---------- 第一步：确认清除原数据 ----------
    Write-Host "【重要】烧录前须知" -ForegroundColor Yellow
    Write-Host "继续后，开发板原有的程序、配置和存储数据将被永久清除，且不会备份。"
    Write-Host "芯片 MAC、eFuse 等硬件信息不会被清除。"
    Write-Warning "请确认你正在烧录的是自己的开发板，且不再需要板上现有内容。"
    if (-not $Auto) {
        $Confirm = Read-Host "确认清除开发板原有数据并继续烧录吗？输入 Y 确认，其他键取消"
        if ($Confirm -notmatch '^[Yy]$') {
            Write-Host "已取消，没有修改开发板。"
            Wait-IfInteractive
            exit 4
        }
    }

    # ---------- 第二步：选择旋转角度 ----------
    Write-Host ""
    Write-Host "请选择要烧录的屏幕方向（相对于原版的方向）：" -ForegroundColor Cyan
    Write-Host "  1 = 原版方向，不旋转（0 度）"
    Write-Host "  2 = 顺时针旋转 90 度"
    Write-Host "  3 = 顺时针旋转 180 度"
    Write-Host "  4 = 顺时针旋转 270 度（等效逆时针 90 度）"
    Write-Host "提示：烧完看屏幕，若方向不对，重跑本程序换一个角度即可。"
    if ($Auto) {
        $script:Choice = "0"
    } else {
        $ChoiceRaw = Read-Host "请输入 1 / 2 / 3 / 4"
        switch ($ChoiceRaw.Trim()) {
            '1' { $script:Choice = '0' }
            '2' { $script:Choice = '90' }
            '3' { $script:Choice = '180' }
            '4' { $script:Choice = '270' }
            default {
                Write-Host "输入无效，已取消。"
                Wait-IfInteractive
                exit 4
            }
        }
    }
    $Selected = $FirmwareMap[$script:Choice]
    $script:Firmware = Join-Path $Root ("firmware\" + $Selected.File)
    Write-Host ("已选择：{0}（{1}）" -f $Selected.Label, $Selected.File) -ForegroundColor Green

    # 校验所选固件完整性
    $ActualHash = (Get-FileHash -Path $script:Firmware -Algorithm SHA256).Hash.ToUpperInvariant()
    if ($ActualHash -ne $Selected.Hash.ToUpperInvariant()) {
        throw "固件完整性校验失败（文件可能损坏），请重新下载并完整解压。"
    }
    Write-Host "固件校验通过（SHA-256 一致）。" -ForegroundColor Green

    # ---------- 第三步：检测串口 ----------
    if (-not $Auto) {
        Read-Host "请用 USB 连接开发板、关闭其他串口软件后按回车继续" | Out-Null
    }

    if ([string]::IsNullOrWhiteSpace($Port)) {
        $SerialMap = Get-ItemProperty -Path "HKLM:\HARDWARE\DEVICEMAP\SERIALCOMM"
        $UsbPorts = @($SerialMap.PSObject.Properties |
            Where-Object { $_.Name -like "*USBSER*" } |
            ForEach-Object { [string]$_.Value } |
            Sort-Object -Unique)
        if ($UsbPorts.Count -eq 1) {
            $Port = $UsbPorts[0]
        } elseif ($UsbPorts.Count -gt 1) {
            Write-Host "检测到多个 USB 串口：$($UsbPorts -join '、')"
            $Port = Read-Host "请输入开发板串口（例如 COM9）"
        } else {
            $AllPorts = @($SerialMap.PSObject.Properties |
                Where-Object { $_.Value -match '^COM\d+$' } |
                ForEach-Object { [string]$_.Value } |
                Sort-Object -Unique)
            if ($AllPorts.Count -gt 0) {
                Write-Host "未自动识别 USB 串口，当前串口列表：$($AllPorts -join '、')"
                $Port = Read-Host "可手动输入开发板串口（例如 COM9）"
            }
        }
    }
    if ([string]::IsNullOrWhiteSpace($Port)) {
        throw "未找到开发板串口，请检查 USB 数据线和设备管理器。"
    }
    $script:Port = $Port.Trim().ToUpperInvariant()
    if ($script:Port -notmatch '^COM\d+$') {
        throw "串口格式不正确，应类似 COM9。"
    }
    Write-Host "将使用串口：$($script:Port)" -ForegroundColor Yellow

    # ---------- 烧录流程 ----------
    Write-Host ""
    Write-Host "[1/2] 正在检查 ESP32-C6 开发板……" -ForegroundColor Cyan
    Test-Device

    Write-Host ""
    Write-Host "[2/2] 正在写入烟花程序并校验，请勿拔线……" -ForegroundColor Cyan
    Write-FirmwareWithRetry -MaxAttempts 3
    if (-not $script:WriteSucceeded) {
        Write-Warning "标准模式未成功，自动切换到 no-stub 兼容模式。"
        Write-FirmwareWithRetry -MaxAttempts 2 -NoStub
    }
    if (-not $script:WriteSucceeded -and -not $Auto) {
        Write-Host ""
        Write-Host "仍可尝试手动下载模式：" -ForegroundColor Yellow
        Write-Host "1. 按住 BOOT 不放。"
        Write-Host "2. 短按一下 RST。"
        Write-Host "3. 松开 BOOT，然后输入 R。"
        $ManualChoice = Read-Host "输入 R 进行最后重试，其他键退出"
        if ($ManualChoice -match '^[Rr]$') {
            Write-FirmwareWithRetry -MaxAttempts 2 -NoStub -Manual
        }
    }
    if (-not $script:WriteSucceeded) {
        throw "固件写入或校验未完成：$($script:LastWriteError)"
    }

    Write-Host ""
    Write-Host "============================================================" -ForegroundColor Green
    Write-Host "烧录成功，写入数据已通过校验！" -ForegroundColor Green
    Write-Host ("本次方向：{0}" -f $Selected.Label) -ForegroundColor Green
    Write-Host "开发板会自动重启并开始播放烟花。"
    Write-Host "之后 USB 供电即可自动播放，无需再接电脑。"
    Write-Host "若屏幕方向不理想，重新运行本程序并选择其他角度即可。"
    Write-Host "============================================================" -ForegroundColor Green
    Wait-IfInteractive
    exit 0
} catch {
    Write-Host ""
    Write-Host "操作未完成：$($_.Exception.Message)" -ForegroundColor Red
    if ($script:EraseCompleted -and -not $script:WriteSucceeded) {
        Write-Warning "固件尚未完整写入。请保持供电并重新运行本程序。"
    } elseif ($script:EraseAttempted) {
        Write-Warning "写入过程曾被中断，请保持供电并重新运行本程序。"
    }
    Write-Host "请检查 USB 数据线、接口、串口占用和开发板型号。"
    Write-Host "也可按住 BOOT，短按一下 RST，再松开 BOOT 后重试。"
    if ($script:TranscriptStarted) {
        Write-Host "详细日志：$LogFile" -ForegroundColor Yellow
    }
    Wait-IfInteractive
    exit 1
} finally {
    if ($script:TranscriptStarted) {
        try {
            Stop-Transcript | Out-Null
        } catch {
        }
    }
}
