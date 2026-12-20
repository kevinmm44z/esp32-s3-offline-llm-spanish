# 🐻 Oso ESP32-S3: LLM en Español 100% Offline en Microcontrolador

Ejecuta un modelo de lenguaje (**LLM arquitectura Llama ~7M parámetros cuantizado en `Q4_0`**) completamente **offline en español** dentro de un **ESP32-S3 N16R8** usando **Arduino IDE** y sin librerías externas.

Conversa en tiempo real por el **Monitor Serie** con streaming token por token, aceleración **dual-core** (Xtensa LX7 @ 240 MHz), gestión de memoria en **8 MB OPI PSRAM** e indicador visual con el **LED RGB integrado**.

---

## ✨ Características principales

- **100% Offline en Español**: Tokenizador SentencePiece BPE (`vocab_size = 2048`) con soporte completo de UTF-8 (tildes, `ñ`, `¿`, `¡`) y fallback de bytes `<0xXX>`.
- **Motor C/C++ autocontenido (`oso_engine.h` / `oso_engine.cpp`)**:
  - Cero dependencias externas (no requiere bibliotecas de terceros).
  - Multiplicación de matrices cuantizada entera **`Q4_0 × Q8_0`** (cuantización dinámica de activaciones a `int8` + producto punto entero).
  - **Ejecución Dual-Core** en ESP32-S3 (`xTaskCreatePinnedToCore` en Core 0 + `loop()` en Core 1) para acelerar las proyecciones grandes.
  - Atención Multi-Head, RoPE (Rotary Positional Embeddings), RMSNorm y SwiGLU.
- **Memoria optimizada en PSRAM**:
  - Pesos (`~4.05 MiB`) + KV-Cache (`float`, `seq_len = 128`) alojados en los **8 MB OPI PSRAM** mediante `ps_malloc()`, dejando **~1.72 MB de PSRAM libre** y **~345 KB de SRAM libre**.
- **Feedback visual con LED RGB integrado (`GPIO 48` / `GPIO 38`)**:
  - 🟢 **Verde breve**: modelo cargado correctamente en PSRAM.
  - 🔴 **Rojo**: error de PSRAM o modelo no encontrado en Flash.
  - 🟣 **Morado**: procesando el prompt de entrada.
  - 🔵 **Parpadeo azul/cian**: generando cada token en tiempo real.
- **Automatización para Windows (1 clic)**: scripts `.bat` para abrir el proyecto en Arduino IDE y subir el modelo binario a la partición Flash sin plugins adicionales.

---

## 📊 Rendimiento real medido en ESP32-S3 N16R8

Pruebas ejecutadas directamente en hardware real (**ESP32-S3 @ 240 MHz, 16 MB Flash, 8 MB OPI PSRAM**) a `115200` baudios:

```text
--- INFO DEL SISTEMA ---
PSRAM total: 8.00 MB | PSRAM libre: 1.72 MB | SRAM libre: 345 KB
Parámetros: max_tokens=96 | temp=0.45 | top_p=0.90 | repeat_penalty=1.15
Modelo: dim=256, hidden=704, layers=8, heads=4, seq=128, vocab=2048
------------------------

Tú: Hola
Oso: No tengas miedo, estoy aquí contigo cuidándote.
[Velocidad: 2.49 tok/s | Tiempo: 4.0s | PSRAM libre: 1.72 MB]

Tú: ¿Qué es el color azul?
Oso: El color azul es como el cielo despejado y el agua del mar.
[Velocidad: 2.52 tok/s | Tiempo: 7.5s | PSRAM libre: 1.72 MB]
```

---

## 📥 Descarga del modelo (`.gguf` y `.bin`)

- **Modelo original cuantizado (`.gguf`)**: [Descargar `oso_es_general_q4.gguf` (4.07 MiB)](https://github.com/kevinmm44z/oso-esp32s3-llm-espanol/raw/main/oso_es_general_q4.gguf) — Llama ~7M parámetros en español, `Q4_0`, listo para usar en PC/llama.cpp o reconvertir.
- **Modelo listo para ESP32-S3 (`.bin`)**: incluido ya convertido en [`Oso_ESP32S3_Serial/model_data/oso_es_q4.bin`](https://github.com/kevinmm44z/oso-esp32s3-llm-espanol/raw/main/Oso_ESP32S3_Serial/model_data/oso_es_q4.bin) (`4.05 MiB`) para flashear directo en `0x410000`.

---

## 🛠️ Hardware requerido

- **Placa**: ESP32-S3 N16R8 (Dual-core Xtensa LX7 @ 240 MHz, **16 MB Flash**, **8 MB OPI PSRAM**).
- **Conexión**: Cable USB conectado a la PC (solo requiere Monitor Serie a `115200` baudios; no necesita pantalla, micrófono ni bocina).

---

## 📁 Estructura del proyecto

```text
├── README.md
├── oso_es_general_q4.gguf           # Modelo original en español (Llama ~7M Q4_0, 4.07 MiB)
├── convert_gguf.py                  # Conversor Python (sin dependencias) de GGUF Q4_0 -> oso_es_q4.bin
├── inspect_gguf.py                  # Inspector de metadatos y tensores GGUF
└── Oso_ESP32S3_Serial/
    ├── Oso_ESP32S3_Serial.ino       # Sketch principal (Arduino IDE / ESP32 Core 3.x+)
    ├── oso_engine.h                 # Cabecera del motor de inferencia y formato OSOB
    ├── oso_engine.cpp               # Motor Llama Q4_0xQ8_0 + SentencePiece BPE + Dual-Core
    ├── partitions.csv               # Tabla de particiones (16 MB Flash, partición 'model' de 8 MB en 0x410000)
    ├── 1_SUBIR_MODELO_FLASH.bat     # Script Windows para grabar el modelo en Flash con esptool
    ├── 2_ABRIR_EN_ARDUINO.bat       # Script Windows para abrir el proyecto en Arduino IDE
    ├── LEEME_WINDOWS.txt            # Guía rápida de 5 pasos para Windows
    └── model_data/
        └── oso_es_q4.bin            # Modelo preconvertido listo para flashear (4.05 MiB)
```

---

## 🚀 Instalación y uso (Windows + Arduino IDE 2.x)

1. **Abrir el proyecto**:
   Haz doble clic en `Oso_ESP32S3_Serial/2_ABRIR_EN_ARDUINO.bat` (o abre `Oso_ESP32S3_Serial.ino`).
2. **Configurar el menú `Herramientas` en Arduino IDE**:
   - **Placa (Board)**: `ESP32S3 Dev Module`
   - **USB CDC On Boot**:
     - `Disabled` si conectas el cable al puerto **UART** (CH343/CP210x).
     - `Enabled` solo si conectas el cable al puerto **USB nativo / OTG**.
   - **Flash Mode**: `DIO 80MHz` *(recomendado en placas ESP32-S3 N16R8 con CH343; `QIO 80MHz` puede fallar al arrancar en algunos módulos)*
   - **Flash Size**: `16MB (128Mb)` *(obligatorio; si lo dejas en 4MB dará `load partition table error!`)*
   - **PSRAM**: `OPI PSRAM` *(obligatorio; en N16R8 los 8 MB de PSRAM son OPI, NO uses `Disabled` ni `QSPI`)*
   - **Partition Scheme**: `Default 4MB with spiffs` (Arduino IDE 2.x detecta y usa automáticamente el archivo `partitions.csv` de la carpeta del sketch).
   - **Puerto (Port)**: el puerto COM de tu placa (ej. `COM3`).
3. **Compilar y subir el firmware**:
   Presiona **Subir (Upload)** en Arduino IDE.
4. **Subir el modelo a la Flash (una sola vez)**:
   Cierra el Monitor Serie si está abierto y ejecuta `Oso_ESP32S3_Serial/1_SUBIR_MODELO_FLASH.bat`. Ingresa tu puerto COM (ej. `COM3`) para grabar `model_data/oso_es_q4.bin` en la dirección `0x410000`.
5. **Chatear**:
   Abre el **Monitor Serie** a **`115200` baudios** con fin de línea **`Ambos NL & CR`** o **`Nueva línea`**.
   - Comandos disponibles:
     - `/temp 0.3` — Cambia la temperatura de muestreo (`0.0` a `2.0`).
     - `/info` — Muestra memoria PSRAM/SRAM libre, arquitectura del modelo y parámetros activos.

---

## 🩺 Solución de problemas frecuentes (Arduino IDE + ESP32-S3)

### 1. Bucle de reinicios (`load partition table error!`)
Si la placa se reinicia sin parar y en el Monitor Serie (`115200` baudios) ves:
```text
E (30) flash_parts: partition 3 invalid - offset 0x210000 size 0x200000 exceeds flash chip size 0x400000
E (30) boot: Failed to verify partition table
E (31) boot: load partition table error!
```
- **Causa:** El *bootloader* quedó configurado para **4 MB (`0x400000`)** o `Flash Mode` está en `QIO` en una placa que requiere `DIO`.
- **Solución:** En **Herramientas**, pon **Flash Size: `16MB (128Mb)`** y **Flash Mode: `DIO 80MHz`**, cierra el Monitor Serie y vuelve a darle a **Subir (Upload)**.

### 2. `[ERROR] No se detectó PSRAM suficiente (se requieren 8 MB OPI PSRAM)`
- **Causa:** **PSRAM** quedó en `Disabled` (por defecto) o `QSPI PSRAM`.
- **Solución:** Cambia **Herramientas → PSRAM → `OPI PSRAM`**, cierra el Monitor Serie y vuelve a subir.

### 3. Error `Acceso denegado` en el puerto COM al subir o usar `1_SUBIR_MODELO_FLASH.bat`
- **Solución:** Cierra la pestaña del **Monitor Serie** antes de subir el sketch o de ejecutar `1_SUBIR_MODELO_FLASH.bat`.

---

## 🔧 Convertir tu propio modelo GGUF (`Q4_0`)

Si tienes otro modelo arquitectura Llama cuantizado en `Q4_0` con normas `F32` y tokenizador SentencePiece BPE:

```bash
python3 inspect_gguf.py tu_modelo.gguf
python3 convert_gguf.py tu_modelo.gguf Oso_ESP32S3_Serial/model_data/oso_es_q4.bin
```
*(No requiere instalar `gguf` ni `numpy`; funciona con Python 3 estándar).*
