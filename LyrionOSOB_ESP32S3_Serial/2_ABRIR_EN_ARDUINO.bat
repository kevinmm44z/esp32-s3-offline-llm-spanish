@echo off
setlocal
set "INO_FILE=%~dp0LyrionOSOB_ESP32S3_Serial.ino"

if not exist "%INO_FILE%" (
    echo [ERROR] No se encontro %INO_FILE%
    pause
    exit /b 1
)

start "" "%INO_FILE%"
