<p align="center">
  <img src="docs/images/portada_esp32s3.jpg" alt="ESP32-S3 N16R8 ejecutando un LLM en español 100% offline" width="100%">
</p>

<h1 align="center">ESP32-S3 Offline LLM in Spanish - Familia Lyrion: Lyrion-X (8.56M) y Lyrion-OSOB (7M)</h1>

<p align="center">
  <strong>Ejecuta un modelo de lenguaje (LLM) en español 100% offline dentro de un ESP32-S3 N16R8 usando Arduino IDE,  (o , )sin Wi-Fi,  (o , )sin APIs,  (o , )sin PC y sin librerías externas.</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Hardware-ESP32--S3%20N16R8-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32-S3 N16R8">
  <img src="https://img.shields.io/badge/Arduino%20IDE-2.x-00979D?style=for-the-badge&logo=arduino&logoColor=white" alt="Arduino IDE 2.x">
  <img src="https://img.shields.io/badge/Engine-Q4__0%20%C3%97%20Q8__0%20Dual--Core-blue?style=for-the-badge" alt="Q4_0 x Q8_0 Dual-Core">
  <img src="https://img.shields.io/badge/Language-Espa%C3%B1ol%20%2F%20Spanish-green?style=for-the-badge" alt="Spanish LLM">
  <img src="https://img.shields.io/badge/Offline-100%25-black?style=for-the-badge" alt="100% Offline">
  <a href="https://huggingface.co/spaces/lyrionx/Lyrion-ESP32-Demo"><img src="https://img.shields.io/badge/Probar%20Demo%20Online-Hugging%20Face%20Spaces-FFD21E?style=for-the-badge&logo=huggingface&logoColor=black" alt="Probar Demo Online"></a>
  <a href="https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF"><img src="https://img.shields.io/badge/Hugging%20Face-Familia%20Lyrion-FFD21E?style=for-the-badge&logo=huggingface&logoColor=black" alt="Hugging Face Lyrion Family"></a>
  <a href="https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish"><img src="https://img.shields.io/badge/GitHub-Codigo%20y%20Firmware-181717?style=for-the-badge&logo=github&logoColor=white" alt="GitHub Codigo y Firmware"></a>
  <img src="https://img.shields.io/badge/License-Apache%202.0-lightgrey?style=for-the-badge" alt="Apache 2.0">
</p>

> **Resumen:** Motor de inferencia **Llama en C/C++** para **ESP32-S3 N16R8** (16 MB Flash,  (o , )8 MB OPI PSRAM) que ejecuta la **familia Lyrion** de nano-LLMs entrenados desde cero en español,  (o , )100% offline desde **Arduino IDE** a **~2.5 tok/s** (Monitor Serie a `115200` baudios). Incluye dos modelos listos para grabar en Flash:
> - **Lyrion-X (8.56M,  (o , )`4.94 MiB`):** modelo general para chat,  (o , )narrativa corta y matemáticas paso a paso con Scratchpad.
> - **Lyrion-OSOB (7M,  (o , )`4.05 MiB`):** modelo ligero enfocado en conversación directa en español.
>
> **Probar Demo Online:** [https://huggingface.co/spaces/lyrionx/Lyrion-ESP32-Demo](https://huggingface.co/spaces/lyrionx/Lyrion-ESP32-Demo) (chat en vivo con Lyrion-X y Lyrion-OSOB en CPU).
>
> **Modelos en Hugging Face:** [lyrionx/Lyrion-ESP32-ES-GGUF](https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF) (archivos GGUF para PC/Android y `.bin` OSOB para ESP32-S3).
>
> **Índice rápido:** [Hardware](#hardware-requerido) · [Guía Arduino IDE](#guía-paso-a-paso-en-arduino-ide) · [Probarlo en PC](#cómo-probar-los-modelos-en-1-minuto) · [Resultados reales](#resultados-en-hardware-real) · [Especialización](#especialización-de-los-modelos) · [Motor C/C++](#arquitectura-del-motor-de-inferencia-oso_engine) · [Benchmarks](#benchmarks-oficiales) · [Modelos y descargas](#modelos-de-la-familia-lyrion) · [Roadmap](#roadmap-próximos-modelos-especializados) · [Solución de errores](#solución-de-problemas-frecuentes) · [FAQ](#preguntas-frecuentes-faq)

---

## Características principales

Este proyecto ejecuta modelos de arquitectura **Llama entrenados desde cero en español** directamente sobre un microcontrolador **ESP32-S3 N16R8** (Dual-core Xtensa LX7 @ 240 MHz,  (o , )**16 MB Flash**,  (o , )**8 MB OPI PSRAM**):

- **Motor C/C++ propio (`oso_engine.h` /  (y  /  en OSOB)`oso_engine.cpp`):** escrito desde cero sin librerías externas. El nombre técnico de los archivos se mantiene por compatibilidad.
- **Multiplicación de matrices `Q4_0 x Q8_0`:** cuantización dinámica de activaciones a `int8` con producto punto entero.
- **Aceleración Dual-Core:** Core 0 (`xTaskCreatePinnedToCore`) y Core 1 (`loop()`) trabajando en paralelo en cada capa.
- **Tokenizador SentencePiece BPE completo en C++:** soporta tildes (`á,  (o , )é,  (o , )í,  (o , )ó,  (o , )ú`),  (o , )`ñ`,  (o , )`¿`,  (o , )`¡`,  (o , )byte-fallback `<0xXX>` y tokens especiales `type == 4` (`Tú:`,  (o , )`Lyrion:`).
- **Gestión de memoria en PSRAM:** pesos y KV-Cache asignados en los 8 MB OPI PSRAM mediante `ps_malloc()`,  (o , )dejando **~1.4-1.7 MB de PSRAM libre** y **~345 KB de SRAM libre**.
- **Indicador LED RGB integrado (`GPIO 48` /  (y  /  en OSOB)`GPIO 38`):** verde (listo),  (o , )morado (leyendo pregunta),  (o , )parpadeo azul/cian (generando token por token),  (o , )rojo (error).
- **Dos sketches listos para abrir en Arduino IDE (familia Lyrion):**
  - **`LyrionX_ESP32S3_Serial/`** *(por defecto: **Lyrion-X (8.56M)**,  (o , )modelo general con chat,  (o , )narrativa corta y matemáticas paso a paso)*.
  - **`LyrionOSOB_ESP32S3_Serial/`** *(**Lyrion-OSOB (7M)**,  (o , )modelo ligero enfocado en conversación directa)*.

---

## Hardware requerido

- **Placa:** `ESP32-S3 N16R8` (**16 MB Flash**,  (o , )**8 MB OPI PSRAM**).
- **Conexión:** cable USB a la PC (Monitor Serie a **`115200` baudios**; no requiere pantalla,  (o , )bocina ni micrófono).

| Conexión por puerto USB /  (y  /  en OSOB)UART | Reverso de la placa (`USB-OTG` /  (y  /  en OSOB)`COM`) |
| :---: | :---: |
| <img src="docs/images/esp32s3_conexion_usb.jpg" alt="Conexión USB ESP32-S3" width="100%"> | <img src="docs/images/esp32s3_reverso.jpg" alt="Reverso ESP32-S3 N16R8" width="100%"> |

---

## Guía paso a paso en Arduino IDE

### Ajustes obligatorios en `Herramientas` (ESP32-S3 N16R8)

| Opción | Valor exacto | Motivo |
| :--- | :--- | :--- |
| **Placa (Board)** | `ESP32S3 Dev Module` | Selección base para S3 |
| **Flash Size** | **`16MB (128Mb)`** | Si queda en `4MB` dará `load partition table error!` |
| **Flash Mode** | **`DIO 80MHz`** | Recomendado en placas N16R8 (evita boot loops de `QIO`) |
| **PSRAM** | **`OPI PSRAM`** | Obligatorio (en N16R8 son 8 MB OPI,  (o , )**no** `Disabled` ni `QSPI`) |
| **Partition Scheme** | `Default 4MB with spiffs` | Arduino IDE 2.x carga automáticamente `partitions.csv` local |
| **USB CDC On Boot** | `Disabled` (puerto UART) /  (y  /  en OSOB)`Enabled` (USB-OTG nativo) | Según el conector donde enchufes el cable |
| **Monitor Serie** | **`115200` baudios** | Fin de línea: `Ambos NL & CR` o `Nueva línea` |

### Paso 1: Abrir el archivo `.ino` (doble clic)
![Abrir el archivo .ino](docs/images/01_abrir_archivo.png)

### Paso 2: Revisar que estén todos los archivos antes de compilar
Verifica que el `.ino`,  (o , )`oso_engine.cpp`,  (o , )`oso_engine.h`,  (o , )`partitions.csv` y `model_data/` estén juntos en la carpeta:
![Archivos antes de compilar](docs/images/02_archivos_antes_de_compilar.png)

### Paso 3: Ubicar el menú **Herramientas** en Arduino IDE
![Ubicar botón Herramientas](docs/images/03_ubicar_herramientas.png)

### Paso 4: Configuración por defecto (NO compilar así)
Por defecto Arduino IDE trae `Flash Size: 4MB` y `PSRAM: Disabled`:
![Herramientas por defecto](docs/images/04_herramientas_por_defecto.png)

### Paso 5: Configuración correcta (`16MB`,  (o , )`DIO 80MHz`,  (o , )`OPI PSRAM`)
![Herramientas configuradas](docs/images/05_herramientas_configuradas.png)

### Paso 6: Cerrar el Monitor Serie antes de subir
Si queda abierto bloqueará el puerto COM/serial (`Acceso denegado`):
![Cerrar Monitor Serie](docs/images/06_cerrar_monitor_serie.png)

### Paso 7: Compilar y subir el firmware
![Compilando y subiendo](docs/images/07_compilando_y_subiendo.png)

### Paso 8: Grabar el modelo en Flash (`0x410000`)
- **En Windows:** cierra el Monitor Serie y haz doble clic en `1_SUBIR_MODELO_FLASH.bat` dentro de la carpeta del modelo que quieras usar (`LyrionX_ESP32S3_Serial/` o `LyrionOSOB_ESP32S3_Serial/`).
- **En macOS /  (y  /  en OSOB)Linux:**
```bash
# Lyrion-X (8.56M) - modelo general (por defecto)
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX --baud 921600 \
  write-flash -z 0x410000 LyrionX_ESP32S3_Serial/model_data/lyrion_x_q4.bin

# Lyrion-OSOB (7M) - conversacion directa
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX --baud 921600 \
  write-flash -z 0x410000 LyrionOSOB_ESP32S3_Serial/model_data/lyrion_osob_7m_q4.bin
```

### Paso 9: Abrir el Monitor Serie (`115200` baudios)
![Ubicar botón Monitor Serie](docs/images/08_ubicar_monitor_serie.png)

### Paso 10: Escribir tu pregunta y chatear offline
![Dónde escribir en el Monitor Serie](docs/images/09_escribir_en_monitor_serie.png)

> **Comandos rápidos en Monitor Serie:** `/info` (memoria y parámetros) · `/temp 0.0` (recomendado para matemáticas Scratchpad en Lyrion-X) · `/temp 0.6` (chat y cuentos en Lyrion-X) · `/temp 0.45` (conversación en Lyrion-OSOB).

---

## Cómo probar los modelos en 1 minuto

Los pesos también están publicados en **Hugging Face**: [lyrionx/Lyrion-ESP32-ES-GGUF](https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF). Puedes probarlos en PC o Colab con Python y `llama.cpp`.

```bash
pip install -q huggingface_hub llama-cpp-python
```

```python
from huggingface_hub import hf_hub_download
from llama_cpp import Llama

REPO = "lyrionx/Lyrion-ESP32-ES-GGUF"

# 1) Lyrion-X (8.56M): matematicas paso a paso con temp=0.0
path_x = hf_hub_download(repo_id=REPO,  (o , )filename="lyrion_x_final_q5_k_m.gguf")
llm_x = Llama(model_path=path_x,  (o , )n_ctx=256,  (o , )verbose=False)

r = llm_x("Tú: 23 + 48\nLyrion:",  (o , )max_tokens=96,  (o , )temperature=0.0,  (o , )top_p=0.9,  (o , )repeat_penalty=1.15)
print("Lyrion-X math:",  (o , )r["choices"][0]["text"].strip())

# 2) Lyrion-X (8.56M): chat con temp=0.6
r = llm_x("Tú: hola,  (o , )cuentame un cuento corto\nLyrion:",  (o , )max_tokens=96,  (o , )temperature=0.6,  (o , )top_p=0.9,  (o , )repeat_penalty=1.15)
print("Lyrion-X chat:",  (o , )r["choices"][0]["text"].strip())

# 3) Lyrion-OSOB (7M): conversacion directa con temp=0.45
path_osob = hf_hub_download(repo_id=REPO,  (o , )filename="lyrion_osob_7m_q4_0.gguf")
llm_osob = Llama(model_path=path_osob,  (o , )n_ctx=128,  (o , )verbose=False)
r = llm_osob("Tú: hola,  (o , )hoy tuve un dia muy pesado\nOso:",  (o , )max_tokens=96,  (o , )temperature=0.45,  (o , )top_p=0.9,  (o , )repeat_penalty=1.15)
print("Lyrion-OSOB chat:",  (o , )r["choices"][0]["text"].strip())
```

También puedes usar `llama-cli` de `llama.cpp` directamente:

```bash
huggingface-cli download lyrionx/Lyrion-ESP32-ES-GGUF lyrion_x_final_q5_k_m.gguf --local-dir ./lyrion
llama-cli -m ./lyrion/lyrion_x_final_q5_k_m.gguf -p "Tú: 23 + 48" --temp 0.0 -n 96
```

---

## Resultados en Hardware Real

Demos grabadas directamente en la **ESP32-S3 N16R8** respondiendo 100% offline con el LED RGB integrado parpadeando al generar cada token:

| Demo 1 - Arranque y respuesta en vivo | Demo 2 - Generación en tiempo real |
| :---: | :---: |
| [![Demo 1 ESP32-S3](docs/videos/demo_1_preview.gif)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_1_sin_audio.mp4) | [![Demo 2 ESP32-S3](docs/videos/demo_2_preview.gif)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_2_sin_audio.mp4) |
| [Ver /  (y  /  en OSOB)descargar video completo (`demo_1_sin_audio.mp4`,  (o , )1.9 MB)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_1_sin_audio.mp4) | [Ver /  (y  /  en OSOB)descargar video completo (`demo_2_sin_audio.mp4`,  (o , )2.8 MB)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_2_sin_audio.mp4) |

### Salida real medida por Serial (`115200` baudios)

**Lyrion-X (8.56M - `lyrion_x_q4.bin`,  (o , )modo Scratchpad y chat):**
```text
--- INFO DEL SISTEMA ---
PSRAM total: 8.00 MB | PSRAM libre: ~1.43 MB | SRAM libre: ~345 KB
Modelo: dim=288,  (o , )layers=8,  (o , )GQA=6/2,  (o , )seq=256,  (o , )vocab=2048
------------------------

Tú: hola
Lyrion: Hola,  (o , )¿Cómo estás?

Tú: 23 + 48   (/temp 0.0)
Lyrion: Unidades: 3+8=11 (queda 1,  (o , )llevo 1). Decenas: 2+4+1=7. Resultado: 71.
```

**Lyrion-OSOB (7M - `lyrion_osob_7m_q4.bin`,  (o , )modo conversación):**
```text
--- INFO DEL SISTEMA ---
PSRAM total: 8.00 MB | PSRAM libre: 1.72 MB | SRAM libre: 345 KB
Parámetros: max_tokens=96 | temp=0.45 | top_p=0.90 | repeat_penalty=1.15
Modelo: dim=256,  (o , )hidden=704,  (o , )layers=8,  (o , )heads=4,  (o , )seq=128,  (o , )vocab=2048
------------------------

Tú: Hola
Oso: No tengas miedo,  (o , )estoy aquí contigo cuidándote.
[Velocidad: 2.49 tok/s | Tiempo: 4.0s | PSRAM libre: 1.72 MB]

Tú: ¿Qué es el color azul?
Oso: El color azul es como el cielo despejado y el agua del mar.
[Velocidad: 2.52 tok/s | Tiempo: 7.5s | PSRAM libre: 1.72 MB]
```

---

## Especialización de los modelos

Ambos modelos pertenecen a la **familia Lyrion**. Fueron diseñados desde cero para operar bajo el límite físico de **8 MB de PSRAM**,  (o , )usando un **vocabulario compacto de 2,048 tokens** (SentencePiece BPE en español). Reducir el vocabulario disminuye el peso de la matriz de *embeddings* (`vocab_size x hidden_size`) y deja la mayor parte de los parámetros disponibles para las capas Transformer.

### 1. Lyrion-X (8.56M) - Modelo General Multipropósito
**En qué está especializado:** Es el modelo principal de la familia. Está diseñado para cubrir **tres tareas distintas dentro de un solo archivo de `4.94 MiB`**:
- **Razonamiento aritmético paso a paso (Scratchpad):** resuelve sumas de dos dígitos con acarreo,  (o , )tablas básicas y operaciones combinadas desglosando el proceso (`Unidades -> Acarreo -> Decenas -> Resultado`) sin depender de una calculadora externa.
- **Generación de historias cortas únicas:** redacta relatos breves distintos en cada ejecución sin repetir plantillas fijas.
- **Conversación básica en español:** responde saludos y turnos cortos de forma variada,  (o , )evitando muletillas repetitivas de asistente genérico.

**Cómo se entrenó:**
- **Arquitectura:** `LlamaForCausalLM` (`hidden_size=288`,  (o , )`8` capas,  (o , )**Grouped-Query Attention 6/2** para ahorrar KV-Cache en PSRAM,  (o , )contexto de `256` tokens,  (o , )`BOS=2`,  (o , )`EOS=3`).
- **Proceso:** Pre-entrenamiento causal desde cero en español seguido de 6 iteraciones de ajuste fino supervisado (hasta la versión **SFT V6.2**,  (o , )con 12,007 ejemplos filtrados a `<= 256` tokens). En las primeras versiones se resolvió el razonamiento aritmético mediante *Scratchpad*; en las últimas se eliminó el comportamiento repetitivo y se separó la inferencia en dos modos: `temp=0.0` para exactitud matemática y `temp=0.6` para conversación y narrativa.
- **Formato de prompt:** `Tú: {mensaje}\nLyrion:` (`BOS=2`,  (o , )`EOS=3`).
- **Exportación:** `PyTorch (FP16)` -> `llama.cpp (GGUF)` -> `convert_gguf.py` -> **`OSOB Q4_0` (`4.94 MiB`)**.

### 2. Lyrion-OSOB (7M) - Modelo Ligero de Conversación Directa
**En qué está especializado:** Es el modelo ligero de la familia (`4.05 MiB` en `Q4_0`),  (o , )enfocado en **conversación corta,  (o , )cercana y directa en español**. Al no reservar capacidad para aritmética paso a paso ni contexto largo,  (o , )ofrece respuestas rápidas y deja **1.72 MB de PSRAM libre** en el ESP32-S3.

**Cómo se entrenó:**
- **Arquitectura:** `Llama` compacta (`dim=256`,  (o , )`hidden_dim=704`,  (o , )`8` capas,  (o , )**MHA 4/4**,  (o , )contexto de `128` tokens,  (o , )vocabulario de `2,048` tokens,  (o , )`BOS=1`,  (o , )`EOS=2`).
- **Proceso:** Entrenado desde cero en español y ajustado específicamente para diálogos breves de un solo turno optimizados para la latencia del microcontrolador.
- **Formato de prompt:** `Tú: {mensaje}\nOso:` (`BOS=1`,  (o , )`EOS=2`). Los archivos C++ conservan el prefijo `Oso:` y los identificadores `oso_engine` por compatibilidad técnica.

---

## Arquitectura del motor de inferencia (`oso_engine`)

El motor está escrito en **C/C++ puro** (`oso_engine.h` /  (y  /  en OSOB)`oso_engine.cpp`) sobre FreeRTOS en el ESP32-S3:

1. **Formato binario `OSOB` (`Q4_0`):** `convert_gguf.py` extrae los tensores de un `.gguf`,  (o , )empaqueta los pesos en bloques `Q4_0` (4 bits por peso + factor de escala `fp16` por bloque de 32) y mantiene las normas RMSNorm en `float32` para estabilidad numérica.
2. **Producto punto entero `Q4_0 x Q8_0`:** en tiempo de ejecución,  (o , )los vectores de activación se cuantizan dinámicamente a `int8` (`Q8_0`),  (o , )evitando multiplicaciones lentas en punto flotante en el bucle principal del Transformer.
3. **Paralelismo Dual-Core:** las multiplicaciones matriz-vector (`matmul`) dividen las filas entre el **Core 0** (tarea dedicada con `xTaskCreatePinnedToCore`) y el **Core 1** (`loop()` principal),  (o , )duplicando el rendimiento frente a un solo núcleo.
4. **Gestión de memoria:** los pesos y el KV-Cache se asignan en los 8 MB de **OPI PSRAM** (`ps_malloc`),  (o , )sosteniendo **~2.5 tok/s**.

---

## Benchmarks oficiales

### A. Compatibilidad en 8 MB OPI PSRAM (ESP32-S3 N16R8)

| Modelo /  (y  /  en OSOB)Variante | Formato | Tamaño archivo | KV-Cache (`float32`) | PSRAM estimada total | ¿Cabe en 8 MB? |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **`lyrion_x_q4.bin`** (Lyrion-X 8.56M) | `OSOB` (`Q4_0`) | **4.94 MiB** | 1.50 MiB (`seq=256`,  (o , )GQA 6/2) | **~6.57 MiB** | **Sí** (~1.43 MiB libres) |
| **`lyrion_osob_7m_q4.bin`** (Lyrion-OSOB 7M) | `OSOB` (`Q4_0`) | **4.05 MiB** | ~2.23 MiB (con buffers) | **~6.28 MiB** | **Sí** (~1.72 MiB libres) |
| `lyrion_x_final_q5_k_m.gguf` | `GGUF` (`Q5_K_M`) | 6.70 MiB | 1.50 MiB | ~8.20+ MiB | **No** *(Android/PC)* |
| `lyrion_x_final_q8_0.gguf` | `GGUF` (`Q8_0`) | 8.73 MiB | 1.50 MiB | ~10.23+ MiB | **No** *(Android/PC)* |
| `lyrion_x_final_f16.gguf` | `GGUF` (`F16`) | 16.38 MiB | 1.50 MiB | ~17.88+ MiB | **No** *(referencia PC)* |

### B. Calidad de lenguaje - Lyrion-X V6.2 (8.56M,  (o , )texto en español no visto)
| Métrica | Resultado | Nota |
| :--- | :---: | :--- |
| **Token Perplexity** (`vocab=2048`) | **22.08** | Medido sobre artículos en español no vistos |
| **Bits-Per-Byte (BPB)** | **1.751** | Menor es mejor (independiente del vocabulario) |
| **Byte Perplexity (`byte_ppl`)** | **3.366** | Comparable con modelos sub-10M |

### C. Precisión matemática - Lyrion-X V6.2 (120 problemas,  (o , )100% Red Neuronal,  (o , )`temp=0.0`)
| Categoría | Exact Match | Observación |
| :--- | :---: | :--- |
| **Sumas de 2 dígitos (con acarreo)** | **100.0%** (40/40) | Razonamiento real vía *Scratchpad* dígito a dígito |
| **Tablas 0-12 (suma/multiplicación)** | **65.0%** | Memoria directa sin *Scratchpad* |
| **Combinadas (`a x b /  (y  /  en OSOB)c`)** | **57.5%** | Sensible a errores de tabla en el Paso 1 |
| **PROMEDIO GLOBAL MATH** | **74.2%** | Sin calculadora ni herramientas externas |

### D. Índice Anti-Perico (10 ejecuciones idénticas,  (o , )`temp=0.6`)
| Modo | Respuestas Únicas | Diversidad (`Distinct-2`) |
| :--- | :---: | :---: |
| **Cuentos** (`"cuentame un cuento corto"`) | **100.0%** | **71.6%** |
| **Chat** (`"hola,  (o , )hoy tuve un día muy pesado"`) | **100.0%** | **89.4%** |

---

## Modelos de la familia Lyrion

**Repositorio unificado en Hugging Face:** [https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF](https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF)

### 1. **Lyrion-X (8.56M) - Modelo General (Por defecto)**
- **Sketch:** `LyrionX_ESP32S3_Serial/LyrionX_ESP32S3_Serial.ino`
- **Formato de prompt:** `Tú: {mensaje}\nLyrion:` (`BOS = 2`,  (o , )`EOS = 3`)
- **Descarga `.bin` para ESP32-S3 (`4.94 MiB`):** [`lyrion_x_q4.bin`](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/LyrionX_ESP32S3_Serial/model_data/lyrion_x_q4.bin)
- **Versiones GGUF para PC /  (y  /  en OSOB)Android (`F16`,  (o , )`Q8_0`,  (o , )`Q5_K_M`):** [Descargar en Hugging Face](https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF)

### 2. **Lyrion-OSOB (7M) - Modelo Ligero de Conversación**
- **Sketch:** `LyrionOSOB_ESP32S3_Serial/LyrionOSOB_ESP32S3_Serial.ino`
- **Formato de prompt:** `Tú: {mensaje}\nOso:` (`BOS = 1`,  (o , )`EOS = 2`)
- **Descarga `.gguf` (`4.07 MiB`,  (o , )publicado como `lyrion_osob_7m_q4_0.gguf`):** [`lyrion_osob_7m_q4_0.gguf`](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/lyrion_osob_7m_q4_0.gguf)
- **Descarga `.bin` para ESP32-S3 (`4.05 MiB`,  (o , )publicado como `lyrion_osob_7m_q4.bin`):** [`lyrion_osob_7m_q4.bin`](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/LyrionOSOB_ESP32S3_Serial/model_data/lyrion_osob_7m_q4.bin)
- **Todos los archivos:** [Descargar en Hugging Face](https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF)

---

## Roadmap: Próximos modelos especializados

Al dedicar el 100% de los **8.56M de parámetros** (`~4.94 MiB` en `Q4_0`) a una sola tarea en lugar de repartirlos entre varias habilidades,  (o , )la precisión en el ESP32-S3 aumenta de forma considerable. Están en desarrollo dos modelos especializados adicionales de la familia Lyrion:

1. **`Lyrion-Math` (Especialista en Matemáticas para Calculadora Offline - En desarrollo):**
   - Enfocado al 100% en razonamiento matemático paso a paso (tablas `0-12`,  (o , )sumas y restas de 2 y 3 dígitos con acarreo/préstamo,  (o , )operaciones combinadas y álgebra lineal básica).
   - Diseñado para integrarse en hardware embebido y calculadoras inteligentes con ESP32-S3,  (o , )con el objetivo de superar el **95% de precisión global** en red neuronal pura.
2. **`Lyrion-Control` (Control IoT: Español natural -> Comandos JSON - En planeación):**
   - Traductor *offline* de instrucciones en español natural a salidas JSON estructuradas para controlar GPIOs,  (o , )relés,  (o , )sensores o servos directamente desde el ESP32-S3 sin Wi-Fi ni asistentes en la nube.
   - Ejemplo: `"prende la luz de la sala 5 minutos"` -> `{"cmd": "gpio",  (o , )"target": "sala",  (o , )"state": 1,  (o , )"min": 5}`.

---

## Estructura del repositorio

```text
├── README.md
├── lyrion_osob_7m_q4_0.gguf          # Lyrion-OSOB (7M) en GGUF Q4_0 (4.07 MiB)
├── convert_gguf.py                   # Conversor puro Python (Q4_0 /  (y  /  en OSOB)F16 -> OSOB .bin)
├── inspect_gguf.py                   # Inspector de metadatos y tensores GGUF
├── LyrionX_ESP32S3_Serial/           # Sketch por defecto (Lyrion-X 8.56M)
│   ├── LyrionX_ESP32S3_Serial.ino
│   ├── oso_engine.h /  (y  /  en OSOB)oso_engine.cpp # Motor Llama Q4_0xQ8_0 + BPE + Dual-Core
│   ├── partitions.csv                # Tabla 16 MB (partición 'model' 8 MB en 0x410000)
│   ├── 1_SUBIR_MODELO_FLASH.bat      # Flasheo Windows con esptool (1 clic)
│   ├── 2_ABRIR_EN_ARDUINO.bat
│   ├── LEEME_WINDOWS.txt
│   └── model_data/lyrion_x_q4.bin
├── LyrionOSOB_ESP32S3_Serial/        # Sketch Lyrion-OSOB (7M)
│   ├── LyrionOSOB_ESP32S3_Serial.ino
│   ├── oso_engine.h /  (y  /  en OSOB)oso_engine.cpp # Mismo motor C++ (nombre técnico mantenido)
│   ├── partitions.csv
│   ├── 1_SUBIR_MODELO_FLASH.bat
│   ├── 2_ABRIR_EN_ARDUINO.bat
│   ├── LEEME_WINDOWS.txt
│   └── model_data/lyrion_osob_7m_q4.bin
└── docs/
    ├── images/                       # Portada,  (o , )fotos de placa y 9 capturas de Arduino IDE
    └── videos/                       # Demos MP4 + previews GIF
```

---

## Solución de problemas frecuentes

- **Bucle de reinicios (`load partition table error!`,  (o , )`exceeds flash chip size 0x400000`):** en Arduino IDE pon **Flash Size: `16MB (128Mb)`** y **Flash Mode: `DIO 80MHz`**,  (o , )cierra el Monitor Serie y vuelve a subir el sketch.
- **`[ERROR] No se detectó PSRAM suficiente`:** cambia **Herramientas -> PSRAM -> `OPI PSRAM`** (no `Disabled` ni `QSPI`) y vuelve a subir.
- **`Acceso denegado` en puerto COM:** cierra la pestaña del **Monitor Serie** antes de subir el firmware o ejecutar `1_SUBIR_MODELO_FLASH.bat`.
- **Puerto Serial mudo:** si conectas al puerto **UART**,  (o , )usa **`USB CDC On Boot: Disabled`**; si conectas al **USB-OTG nativo**,  (o , )usa **`Enabled`**.

---

## Convertir tu propio modelo GGUF (`Q4_0` o `F16`)

```bash
python3 inspect_gguf.py tu_modelo.gguf
python3 convert_gguf.py tu_modelo.gguf LyrionX_ESP32S3_Serial/model_data/mi_modelo_q4.bin
```
*(No requiere instalar `gguf` ni `numpy`; funciona con Python 3 estándar).*

---

## Limitaciones técnicas

Este es un proyecto de ingeniería de **TinyML /  (y  /  en OSOB)Edge AI** en 7M-8.56M de parámetros:
- **Sin conocimiento enciclopédico:** con menos de 5 MiB de pesos no almacena hechos del mundo,  (o , )historia ni ciencia compleja; ante preguntas fuera de dominio puede divagar o caer en estilo narrativo.
- **Contexto corto:** máximo `256` tokens en Lyrion-X (8.56M) y `128` en Lyrion-OSOB (7M),  (o , )orientado a turnos cortos.
- **Tramas largas:** en relatos de más de 4-5 oraciones puede mezclar personajes por el límite físico de `hidden_size=288`.

---

## Preguntas Frecuentes (FAQ)

**¿Se puede correr un LLM en español 100% offline en un ESP32-S3?**
Sí. Con un **ESP32-S3 N16R8** (16 MB Flash + 8 MB OPI PSRAM),  (o , )cuantización `Q4_0` y el motor dual-core `oso_engine.cpp` incluido en este repositorio,  (o , )puedes ejecutar modelos Llama en español de 7M-8.56M parámetros a ~2.5 tokens/s sin Wi-Fi ni librerías externas.

**¿Qué placas ESP32-S3 son compatibles?**
Cualquier placa **ESP32-S3 N16R8** (16 MB Flash,  (o , )8 MB **OPI PSRAM**),  (o , )como DevKitC-1 N16R8 y clones equivalentes. No funciona en placas sin PSRAM o con solo 2 MB/4 MB de PSRAM porque los pesos (`4.05-4.94 MiB`) + KV-Cache (`1.5-2.2 MiB`) requieren **~6.3-6.6 MiB** de PSRAM total.

**¿Cuál es la diferencia entre Lyrion-X (8.56M) y Lyrion-OSOB (7M)?**
- **`LyrionX_ESP32S3_Serial/`** *(por defecto)*: **Lyrion-X (8.56M)**,  (o , )modelo general con matemáticas *Scratchpad* (100% en sumas de 2 dígitos con `/temp 0.0`),  (o , )narrativa corta y chat en español.
- **`LyrionOSOB_ESP32S3_Serial/`**: **Lyrion-OSOB (7M)**,  (o , )modelo ligero (`4.05 MiB`),  (o , )enfocado en conversación directa en español (`/temp 0.45`).

**¿Puedo usar modelos `.gguf` propios en lugar de los incluidos?**
Sí. Si tu modelo es arquitectura Llama cuantizado en `Q4_0` o `F16` con normas `F32` y tokenizador SentencePiece BPE,  (o , )conviértelo con `convert_gguf.py` y flashea el `.bin` resultante en `0x410000`.

---

## Créditos y enlaces

- **Código y firmware (GitHub):** [kevinmm44z/esp32-s3-offline-llm-spanish](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish)
- **Modelos (Hugging Face):** [lyrionx/Lyrion-ESP32-ES-GGUF](https://huggingface.co/lyrionx/Lyrion-ESP32-ES-GGUF)
- **Licencia:** Apache 2.0

Si este proyecto te sirvió para ejecutar **Edge AI /  (y  /  en OSOB)TinyML /  (y  /  en OSOB)LLMs en español en ESP32-S3**,  (o , )deja una estrella en el repositorio.
