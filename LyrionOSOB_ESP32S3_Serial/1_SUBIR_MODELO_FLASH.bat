@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul

echo ==================================================
echo   SUBIR MODELO LYRION-OSOB (lyrion_osob_7m_q4.bin) A ESP32-S3
echo ==================================================
echo.
set "MODEL_FILE=%~dp0model_data\lyrion_osob_7m_q4.bin"
if not exist "%MODEL_FILE%" (
    echo [ERROR] No se encontro el archivo del modelo:
    echo   %MODEL_FILE%
    pause
    exit /b 1
)

set /p COM_PORT=Ingresa el puerto COM de tu ESP32-S3 (ej. COM3): 
if "%COM_PORT%"=="" (
    echo [ERROR] Debes ingresar un puerto COM valido.
    pause
    exit /b 1
)

set "ESPTOOL="
for /f "delims=" %%F in ('dir /b /s "%LOCALAPPDATA%\Arduino15\packages\esp32\tools\esptool_py\esptool.exe" 2^>nul') do (
    set "ESPTOOL=%%F"
)
if "%ESPTOOL%"=="" (
    where esptool.exe >nul 2>&1
    if !errorlevel!==0 set "ESPTOOL=esptool.exe"
)

echo.
echo Grabando lyrion_osob_7m_q4.bin en %COM_PORT% (offset 0x410000)...
echo Nota: Cierra el Monitor Serie de Arduino IDE antes de continuar.
echo.

if not "%ESPTOOL%"=="" (
    "%ESPTOOL%" --chip esp32s3 --port %COM_PORT% --baud 921600 --before default_reset --after hard_reset write_flash -z 0x410000 "%MODEL_FILE%"
) else (
    where python >nul 2>&1
    if !errorlevel!==0 (
        python -m esptool --chip esp32s3 --port %COM_PORT% --baud 921600 --before default_reset --after hard_reset write_flash -z 0x410000 "%MODEL_FILE%"
    ) else (
        echo [ERROR] No se encontro esptool.exe ni Python con esptool.
        echo Instala el soporte de placas "esp32" en Arduino IDE primero.
        pause
        exit /b 1
    )
)

if %errorlevel% neq 0 (
    echo.
    echo [ERROR] Fallo la grabacion. Cierra el Monitor Serie y verifica el puerto %COM_PORT%.
    pause
    exit /b 1
)

echo.
echo [OK] lyrion_osob_7m_q4.bin grabado en 0x410000.
echo Abre el Monitor Serie en Arduino IDE a 115200 baudios.
pause
