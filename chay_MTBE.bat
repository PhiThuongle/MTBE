@echo off
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul
cd /d "%~dp0"

rem ======================================================================
rem  Chay thuc nghiem MTBE (Bang 4)
rem
rem  Cach 1 - menu:   nhap dup file nay
rem  Cach 2 - tham so dong lenh:
rem     chay_MTBE.bat [so_lan] [N t G] [N t G] ...
rem  Vi du:
rem     chay_MTBE.bat 30
rem     chay_MTBE.bat 50 40 4 4 80 8 4
rem  Khong nhap N t G -> chay 5 cau hinh mac dinh cua Bang 4.
rem  Ket qua: %~dp0ket_qua\<ngay_gio>\
rem ======================================================================

set "INTERACTIVE=1"
if not "%~1"=="" (
    set "INTERACTIVE=0"
    goto :from_args
)
goto :menu

:from_args
set "SETTINGS="
set "RUNS=%~1"
shift
:collect_args
if "%~1"=="" goto :run
set "SETTINGS=!SETTINGS! %~1"
shift
goto :collect_args

rem ----------------------------------------------------------------------
:menu
set "RUNS="
set "SETTINGS="
set "STAMP="
cls
echo ==============================================================
echo   THUC NGHIEM MTBE - Bang 4
echo ==============================================================
echo   1. Chay benchmark
echo   2. Chay demo (kiem tra nhanh)
echo   0. Thoat
echo.
set "C="
set /p "C=Chon (1, 2, 0): "
if "%C%"=="2" goto :demo
if "%C%"=="0" exit /b 0
if not "%C%"=="1" goto :menu

echo.
set /p "RUNS=So lan chay moi cau hinh [Enter = 30]: "
if "%RUNS%"=="" set "RUNS=30"

echo.
echo   Cau hinh tham so:
echo   1. Mac dinh 5 cau hinh: (50,5,4) (60,6,4) (70,7,4) (80,8,4) (90,10,4)
echo   2. Tu nhap
set "M="
set /p "M=Chon [Enter = 1]: "
if not "%M%"=="2" goto :run

echo.
echo   Nhap tung cau hinh dang:  N t G     (Enter de ket thuc)
echo     N = tong so nguoi dung
echo     t = nguong: so nguoi toi thieu can hop tac de giai ma
echo     G = so nhom
echo   Dieu kien: N ^<= 100, G ^<= 10, t ^<= N/G.
:input_loop
set "LINE="
set /p "LINE=  N t G: "
if "!LINE!"=="" goto :input_done
set "CNT=0"
for %%x in (!LINE!) do set /a CNT+=1
if not "!CNT!"=="3" (
    echo     Can dung 3 so, vi du: 50 5 4
    goto :input_loop
)
set "SETTINGS=!SETTINGS! !LINE!"
goto :input_loop
:input_done
if "!SETTINGS!"=="" echo   Khong nhap cau hinh nao - dung mac dinh.

rem ----------------------------------------------------------------------
:run
if "%RUNS%"=="" set "RUNS=30"
for /f %%t in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd_HHmmss" 2^>nul') do set "STAMP=%%t"
if not defined STAMP set "STAMP=run_%RANDOM%"
set "OUT=%~dp0ket_qua\%STAMP%"
mkdir "%OUT%" >nul 2>&1

echo.
echo Thu muc ket qua: %OUT%
echo Dang ghi cau hinh may...
call :system_info "%OUT%\cau_hinh_may.txt"

> "%OUT%\tham_so.txt" echo He ma hoa: MTBE   So lan chay moi cau hinh: %RUNS%
if "!SETTINGS!"=="" (
    >> "%OUT%\tham_so.txt" echo Cau hinh: mac dinh 5 cau hinh cua Bang 4
) else (
    >> "%OUT%\tham_so.txt" echo Cau hinh N t G:!SETTINGS!
)

echo.
set "ERR=0"
"%~dp0bin\bench_mtbe.exe" %RUNS% "%OUT%\MTBE_table4_results.csv" !SETTINGS!
if errorlevel 1 set "ERR=1"

echo.
echo ==============================================================
if "%ERR%"=="0" echo  XONG. Ket qua nam trong:
if not "%ERR%"=="0" echo  CO LOI - xem thong bao o tren. Ket qua neu co nam trong:
echo  %OUT%
echo    MTBE_table4_results.csv      so lieu tung cau hinh + cau hinh may
echo    MTBE_table4_results_report.txt bao cao (cau hinh may, giao thuc, bang)
echo    cau_hinh_may.txt             cau hinh chi tiet (Windows)
echo ==============================================================
if "%INTERACTIVE%"=="1" (
    pause
    goto :menu
)
exit /b %ERR%

rem ----------------------------------------------------------------------
:demo
echo.
"%~dp0bin\mtbe.exe"
echo.
pause
goto :menu

rem ----------------------------------------------------------------------
:system_info
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
 "$ErrorActionPreference='SilentlyContinue';" ^
 "$c=Get-CimInstance Win32_Processor; $s=Get-CimInstance Win32_ComputerSystem; $o=Get-CimInstance Win32_OperatingSystem; $m=Get-CimInstance Win32_PhysicalMemory; $b=Get-CimInstance Win32_BaseBoard;" ^
 "'Thoi gian       : ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss');" ^
 "'Ten may         : ' + $env:COMPUTERNAME;" ^
 "'Hang / Model    : ' + $s.Manufacturer + ' ' + $s.Model;" ^
 "'Mainboard       : ' + $b.Manufacturer + ' ' + $b.Product;" ^
 "'CPU             : ' + (($c | ForEach-Object { $_.Name.Trim() }) -join '; ');" ^
 "'So nhan / luong : ' + (($c | Measure-Object NumberOfCores -Sum).Sum) + ' nhan, ' + (($c | Measure-Object NumberOfLogicalProcessors -Sum).Sum) + ' luong';" ^
 "'Xung nhip       : ' + (($c | Select-Object -First 1).MaxClockSpeed) + ' MHz (max), hien tai ' + (($c | Select-Object -First 1).CurrentClockSpeed) + ' MHz';" ^
 "'L2 / L3 cache   : ' + (($c | Select-Object -First 1).L2CacheSize) + ' KB / ' + (($c | Select-Object -First 1).L3CacheSize) + ' KB';" ^
 "'RAM             : ' + [math]::Round($s.TotalPhysicalMemory/1GB,1) + ' GB (' + (($m | ForEach-Object { [string][math]::Round($_.Capacity/1GB) + 'GB@' + $_.ConfiguredClockSpeed + 'MHz' }) -join ', ') + ')';" ^
 "'He dieu hanh    : ' + $o.Caption + ' ' + $o.OSArchitecture + ' (version ' + $o.Version + ', build ' + $o.BuildNumber + ')';" ^
 "'Power plan      : ' + ((powercfg /getactivescheme) -replace '^.*\((.*)\).*$','$1');" ^
 "'Nguon dien      : ' + $(if ((Get-CimInstance Win32_Battery) -eq $null) { 'khong co pin (may ban)' } elseif ((Get-CimInstance Win32_Battery).BatteryStatus -eq 2) { 'dang cam sac' } else { 'dang dung pin' })" ^
 > "%~1" 2>nul
if not exist "%~1" echo (Khong lay duoc cau hinh bang PowerShell - xem phan cau hinh trong *_report.txt) > "%~1"
type "%~1"
exit /b 0
