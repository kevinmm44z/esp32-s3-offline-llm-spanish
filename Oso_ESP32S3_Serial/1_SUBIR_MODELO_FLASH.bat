@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul

echo ==================================================
echo   SUBIR MODELO OSO (oso_es_q4.bin) A FLASH ESP32-S3
echo ==================================================
echo.
set "MODEL_FILE=%~dp0model_data\oso_es_q4.bin"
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

REM 1. Buscar esptool.exe instalado por Arduino IDE (ESP32 Core)
for /f "delims=" %%F in ('dir /b /s "%LOCALAPPDATA%\Arduino15\packages\esp32\tools\esptool_py\esptool.exe" 2^>nul') do (
    set "ESPTOOL=%%F"
)

REM 2. Si no se encontro, buscar en PATH
if "%ESPTOOL%"=="" (
    where esptool.exe >nul 2>&1
    if !errorlevel!==0 set "ESPTOOL=esptool.exe"
)

echo.
echo Grabando oso_es_q4.bin en %COM_PORT% (offset 0x410000)...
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
    echo [ERROR] Fallo la grabacion. Verifica:
    echo  1. Que el puerto %COM_PORT% sea el correcto.
    echo  2. Que el Monitor Serie de Arduino IDE este CERRADO.
    echo  3. Si falla al conectar, manten presionado BOOT y presiona RESET.
    pause
    exit /b 1
)

echo.
echo [OK] Modelo grabado correctamente en la particion 'model' (0x410000).
echo Ahora puedes abrir el Monitor Serie en Arduino IDE a 115200 baudios.
pause
