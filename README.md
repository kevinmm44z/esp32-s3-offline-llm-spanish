<p align="center">
  <img src="docs/images/portada_esp32s3.jpg" alt="ESP32-S3 N16R8 ejecutando LLM en español 100% offline" width="100%">
</p>

<h1 align="center">ESP32-S3 Offline LLM in Spanish — Lyrion-X (8.56M) &amp; Oso (7M)</h1>

<p align="center">
  <strong>Corre un modelo de lenguaje (LLM) en español 100% offline dentro de un ESP32-S3 N16R8 usando Arduino IDE — sin Wi-Fi, sin APIs, sin PC y sin librerías externas.</strong>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Hardware-ESP32--S3%20N16R8-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32-S3 N16R8">
  <img src="https://img.shields.io/badge/Arduino%20IDE-2.x-00979D?style=for-the-badge&logo=arduino&logoColor=white" alt="Arduino IDE 2.x">
  <img src="https://img.shields.io/badge/Engine-Q4__0%20%C3%97%20Q8__0%20Dual--Core-blue?style=for-the-badge" alt="Q4_0 x Q8_0 Dual-Core">
  <img src="https://img.shields.io/badge/Language-Espa%C3%B1ol%20%2F%20Spanish-green?style=for-the-badge" alt="Spanish LLM">
  <img src="https://img.shields.io/badge/Offline-100%25-black?style=for-the-badge" alt="100% Offline">
  <a href="https://huggingface.co/TU_USUARIO/Lyrion-X-8.5M-ES-GGUF"><img src="https://img.shields.io/badge/Hugging%20Face-GGUF%20Models-FFD21E?style=for-the-badge&logo=huggingface&logoColor=black" alt="Hugging Face GGUF Models"></a>
  <img src="https://img.shields.io/badge/License-Apache%202.0-lightgrey?style=for-the-badge" alt="Apache 2.0">
</p>

> **TL;DR / Quick Summary:** Open-source **C/C++ Llama inference engine** for **ESP32-S3 N16R8** (16 MB Flash, 8 MB OPI PSRAM) running **Spanish-language LLMs trained from scratch** completely offline via **Arduino IDE** at **~2.5 tok/s** (`115200` baud Serial Monitor). Includes two ready-to-flash models: **Lyrion-X (8.56M, `4.94 MiB`, general chat + unique stories + Scratchpad math)** and **Oso (~7M, `4.05 MiB`, conversational Spanish)**, a pure-Python **GGUF → OSOB (`Q4_0`) converter**, and 1-click Windows flashing scripts.
>
> **Índice rápido:** [Hardware](#-hardware-requerido) · [Guía Arduino IDE](#-guía-paso-a-paso-en-arduino-ide) · [Videos en vivo](#-resultados-en-hardware-real-videos-sin-audio) · [Cómo se entrenaron](#-cómo-se-entrenaron-los-modelos-lyrion-x-y-oso) · [Motor C/C++](#-arquitectura-del-motor-de-inferencia-oso_engine) · [Benchmarks](#-benchmarks-oficiales) · [Modelos y descargas](#-modelos-de-ia-disponibles-en-este-repositorio) · [Roadmap](#-roadmap-próximos-modelos-especializados) · [Solución de errores](#-solución-de-problemas-frecuentes) · [FAQ](#-preguntas-frecuentes-faq)

---

## ⚡ ¿Qué hace especial este proyecto?

Casi todos los demos de LLMs en microcontroladores están en inglés. Este proyecto corre modelos **Llama entrenados desde cero en español** directamente sobre un **ESP32-S3 N16R8** (Dual-core Xtensa LX7 @ 240 MHz, **16 MB Flash**, **8 MB OPI PSRAM**):

- **Motor C/C++ propio (`oso_engine.h` / `oso_engine.cpp`)** — cero librerías de terceros.
- **Multiplicación de matrices `Q4_0 × Q8_0`** — cuantización dinámica de activaciones a `int8` + producto punto entero.
- **Aceleración Dual-Core** — Core 0 (`xTaskCreatePinnedToCore`) + Core 1 (`loop()`) trabajando en paralelo en cada capa.
- **Tokenizador SentencePiece BPE completo en C++** — soporta tildes (`á, é, í, ó, ú`), `ñ`, `¿`, `¡`, byte-fallback `<0xXX>` y tokens especiales `type == 4` (`Tú:`, `Lyrion:`).
- **Memoria en PSRAM** — pesos + KV-Cache en los 8 MB OPI PSRAM mediante `ps_malloc()`, dejando **~1.4–1.7 MB de PSRAM libre** y **~345 KB de SRAM libre**.
- **LED RGB integrado (`GPIO 48` / `GPIO 38`)** — 🟢 verde (listo), 🟣 morado (leyendo pregunta), 🔵 parpadeo azul/cian (generando token por token), 🔴 rojo (error).
- **Dos sketches listos para doble clic en Arduino IDE**:
  - **`LyrionX_ESP32S3_Serial/`** ⭐ *(por defecto — modelo general con chat, cuentos y matemáticas Scratchpad)*.
  - **`Oso_ESP32S3_Serial/`** *(complemento especializado en conversación directa)*.

---

## 🛠️ Hardware requerido

- **Placa:** `ESP32-S3 N16R8` (**16 MB Flash**, **8 MB OPI PSRAM**).
- **Conexión:** solo cable USB a la PC (Monitor Serie a **`115200` baudios**; no requiere pantalla, bocina ni micrófono).

| Conexión por puerto USB / UART | Reverso de la placa (`USB-OTG` / `COM`) |
| :---: | :---: |
| <img src="docs/images/esp32s3_conexion_usb.jpg" alt="Conexión USB ESP32-S3" width="100%"> | <img src="docs/images/esp32s3_reverso.jpg" alt="Reverso ESP32-S3 N16R8" width="100%"> |

---

## 🚀 Guía paso a paso en Arduino IDE

### Ajustes obligatorios en `Herramientas` (evita errores en ESP32-S3 N16R8)

| Opción | Valor exacto | Por qué |
| :--- | :--- | :--- |
| **Placa (Board)** | `ESP32S3 Dev Module` | Selección base para S3 |
| **Flash Size** | **`16MB (128Mb)`** | Si queda en `4MB` dará `load partition table error!` |
| **Flash Mode** | **`DIO 80MHz`** | Recomendado en placas N16R8 (evita boot loops de `QIO`) |
| **PSRAM** | **`OPI PSRAM`** | Obligatorio (en N16R8 son 8 MB OPI, **no** `Disabled` ni `QSPI`) |
| **Partition Scheme** | `Default 4MB with spiffs` | Arduino IDE 2.x carga automáticamente `partitions.csv` local |
| **USB CDC On Boot** | `Disabled` (puerto UART) / `Enabled` (USB-OTG nativo) | Según el conector donde enchufes el cable |
| **Monitor Serie** | **`115200` baudios** | Fin de línea: `Ambos NL & CR` o `Nueva línea` |

### Paso 1: Abrir el archivo `.ino` (doble clic)
![Abrir el archivo .ino](docs/images/01_abrir_archivo.png)

### Paso 2: Revisar que estén todos los archivos antes de compilar
Verifica que el `.ino`, `oso_engine.cpp`, `oso_engine.h`, `partitions.csv` y `model_data/` estén juntos en la carpeta:
![Archivos antes de compilar](docs/images/02_archivos_antes_de_compilar.png)

### Paso 3: Ubicar el menú **Herramientas** en Arduino IDE
![Ubicar botón Herramientas](docs/images/03_ubicar_herramientas.png)

### Paso 4: Configuración por defecto (⚠️ NO compilar así)
Por defecto Arduino IDE trae `Flash Size: 4MB` y `PSRAM: Disabled`:
![Herramientas por defecto](docs/images/04_herramientas_por_defecto.png)

### Paso 5: Configuración correcta (`16MB`, `DIO 80MHz`, `OPI PSRAM`)
![Herramientas configuradas](docs/images/05_herramientas_configuradas.png)

### Paso 6: Cerrar el Monitor Serie antes de subir
Si queda abierto bloqueará el puerto COM/serial (`Acceso denegado`):
![Cerrar Monitor Serie](docs/images/06_cerrar_monitor_serie.png)

### Paso 7: Compilar y subir el firmware
![Compilando y subiendo](docs/images/07_compilando_y_subiendo.png)

### Paso 8: Grabar el modelo en Flash (`0x410000`)
- **En Windows:** cierra el Monitor Serie y haz doble clic en `1_SUBIR_MODELO_FLASH.bat` dentro de la carpeta del modelo que quieras usar (`LyrionX_ESP32S3_Serial/` o `Oso_ESP32S3_Serial/`).
- **En macOS / Linux:**
```bash
# Lyrion-X (por defecto — modelo general)
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX --baud 921600 \
  write-flash -z 0x410000 LyrionX_ESP32S3_Serial/model_data/lyrion_x_q4.bin

# Oso (complemento especializado)
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX --baud 921600 \
  write-flash -z 0x410000 Oso_ESP32S3_Serial/model_data/oso_es_q4.bin
```

### Paso 9: Abrir el Monitor Serie (`115200` baudios)
![Ubicar botón Monitor Serie](docs/images/08_ubicar_monitor_serie.png)

### Paso 10: Escribir tu pregunta y chatear offline
![Dónde escribir en el Monitor Serie](docs/images/09_escribir_en_monitor_serie.png)

> **Comandos rápidos en Monitor Serie:** `/info` (memoria y parámetros) · `/temp 0.0` (recomendado para matemáticas *Scratchpad* en Lyrion-X) · `/temp 0.45` (conversación).

---

## 🎥 Resultados en Hardware Real (Videos sin audio)

Demos grabadas directamente en la **ESP32-S3 N16R8** respondiendo 100% offline con el LED RGB integrado parpadeando al generar cada token *(pistas de audio eliminadas)*:

| Demo 1 — Arranque y respuesta en vivo | Demo 2 — Generación en tiempo real |
| :---: | :---: |
| [![Demo 1 ESP32-S3](docs/videos/demo_1_preview.gif)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_1_sin_audio.mp4) | [![Demo 2 ESP32-S3](docs/videos/demo_2_preview.gif)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_2_sin_audio.mp4) |
| [▶️ Ver / descargar video completo (`demo_1_sin_audio.mp4`, 1.9 MB)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_1_sin_audio.mp4) | [▶️ Ver / descargar video completo (`demo_2_sin_audio.mp4`, 2.8 MB)](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/docs/videos/demo_2_sin_audio.mp4) |

### Salida real medida por Serial (`115200` baudios)

**Lyrion-X (8.56M — `lyrion_x_q4.bin`, modo Scratchpad y chat):**
```text
--- INFO DEL SISTEMA ---
PSRAM total: 8.00 MB | PSRAM libre: ~1.43 MB | SRAM libre: ~345 KB
Modelo: dim=288, layers=8, GQA=6/2, seq=256, vocab=2048
------------------------

Tú: hola
Lyrion: Hola, ¿Cómo estás?

Tú: 23 + 48   (/temp 0.0)
Lyrion: Unidades: 3+8=11 (queda 1, llevo 1). Decenas: 2+4+1=7. Resultado: 71.
```

**Oso (~7M — `oso_es_q4.bin`, modo conversación):**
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

## 🧠 Cómo se entrenaron los modelos (Lyrion-X y Oso)

Ambos modelos fueron diseñados específicamente para operar bajo el límite estricto de **8 MB de PSRAM**, usando un **vocabulario compacto de 2,048 tokens** (SentencePiece BPE en español). Un vocabulario pequeño es clave en TinyML: reduce drásticamente el tamaño de la matriz de *embeddings* (`vocab_size × hidden_size`), dejando la mayor parte de los parámetros disponibles para las capas Transformer reales.

### 1. Entrenamiento de Lyrion-X (8.56M) — De cero a SFT V6.2

**Lyrion-X** se construyó en PyTorch (`transformers` + `LlamaForCausalLM`) siguiendo un proceso iterativo en dos fases:

#### Fase A: Pre-entrenamiento Base (desde cero)
- **Tokenizador:** SentencePiece BPE entrenado desde cero en español (`2,048` tokens, `BOS=2`, `EOS=3`, `PAD=0`) con soporte completo de tildes, `ñ` y signos `¿¡`.
- **Arquitectura:** `LlamaForCausalLM` con `hidden_size=288`, `8` capas, **Grouped-Query Attention (GQA 6/2)** para reducir el tamaño del KV-Cache en PSRAM y `n_ctx=256`.
- **Objetivo:** Modelado de lenguaje causal puro sobre corpus en español (*FineWeb-2* / textos en español) para adquirir gramática y estructura del idioma.

#### Fase B: Evolución del SFT (V1 → V6.2)
El ajuste fino supervisado (*Supervised Fine-Tuning*) iteró 6 generaciones para resolver los problemas típicos de modelos sub-10M:
1. **V1–V4 (Aritmética con Scratchpad):** Una red de 8.5M falla al predecir `48 + 36` en un solo paso. Al entrenarla con razonamiento explícito dígito a dígito (`Unidades -> Acarreo -> Decenas -> Resultado`), aprendió el algoritmo general y alcanzó `eval_loss = 0.0027` en matemáticas puras.
2. **V5–V6.0 (Eliminación del "Modo Perico"):** Se eliminaron respuestas repetidas y se introdujeron cuentos 100% únicos (*TinyStories* en español) junto con separación de temperaturas (`temp=0.0` para exactitud matemática, `temp=0.6` para creatividad).
3. **V6.1 (Integración de Conversación):** Se sumaron diálogos reales de `OpenAssistant/oasst1`, logrando 4/4 en pruebas matemáticas y cuentos distintos, pero heredando muletillas robóticas (*"¿En qué puedo ayudarte hoy?"*).
4. **V6.2 (Pulido Final — Versión Publicada):** Se aplicó un filtro anti-muletillas de asistente, se balancearon los cuentos a 2,000 ejemplos para no dominar los tokens de chat, y se combinó `SpanishCasualChat` + `oasst2` + `oasst1`.

#### Dataset Final SFT V6.2 (`12,007` ejemplos filtrados a `<= 256` tokens)
| Pilar | Fuente | Ejemplos | Objetivo |
| :--- | :--- | :---: | :--- |
| **1. Matemáticas Scratchpad** | Generador propio (Tablas `0–12`, divisiones exactas, sumas 2 dígitos con acarreo, combinadas `a x b / c`) | **6,207** | Razonamiento paso a paso 100% neuronal |
| **2. Cuentos Únicos** | `robrenaud/multilingual_tinystories` (filtrado ES, 110–380 chars, deduplicado) | **2,000** | Narrativa variada sin memorizar plantillas |
| **3. Conversación Real** | `mariagrandury/SpanishCasualChat` + `OpenAssistant/oasst2` + `oasst1` (sin muletillas) | **3,800** | Diálogo fluido y natural en español |

- **Hiperparámetros V6.2:** 5 épocas, `batch_size=32`, `lr=5e-4` (scheduler `cosine`, `warmup_steps=60`), `weight_decay=0.02`, `FP16`. El mejor checkpoint se seleccionó automáticamente en la **Época 3 (`Validation Loss = 1.2535`)**.
- **Pipeline de exportación:** `PyTorch HF (FP16)` → `llama.cpp (GGUF F16 / Q8_0 / Q5_K_M)` → `convert_gguf.py` → **`OSOB Q4_0` (`4.94 MiB`)** para ESP32-S3.

### 2. Entrenamiento de Oso (~7M) — Complemento Conversacional
**Oso** utiliza una arquitectura Llama más compacta (`dim=256`, `hidden_dim=704`, `8` capas, **MHA 4/4**, `seq_len=128`, `2,048` tokens, `BOS=1`, `EOS=2`). Fue entrenado específicamente para **conversación corta y directa en español**, sacrificando la aritmética *Scratchpad* y la ventana de 256 tokens a cambio de pesar solo **`4.05 MiB`** en `Q4_0` y dejar **`1.72 MB` de PSRAM libre** en el ESP32-S3.

---

## ⚙️ Arquitectura del Motor de Inferencia (`oso_engine`)

El motor está escrito en **C/C++ puro** (`oso_engine.h` / `oso_engine.cpp`) para correr directamente sobre FreeRTOS en el ESP32-S3:

1. **Formato binario `OSOB` (`Q4_0`):** `convert_gguf.py` extrae los tensores de un archivo `.gguf`, empaqueta los pesos en bloques `Q4_0` (4 bits por peso + factor de escala `fp16` por bloque de 32) y mantiene las normas RMSNorm en `float32` para preservar estabilidad numérica.
2. **Producto punto entero `Q4_0 × Q8_0`:** En tiempo de ejecución, los vectores de activación se cuantizan dinámicamente a `int8` (`Q8_0`), evitando multiplicaciones lentas en punto flotante en el bucle más pesado del Transformer.
3. **Paralelismo Dual-Core:** Las multiplicaciones matriz-vector (`matmul`) dividen las filas entre el **Core 0** (tarea dedicada con `xTaskCreatePinnedToCore`) y el **Core 1** (`loop()` principal), duplicando prácticamente el rendimiento frente a un solo núcleo.
4. **Gestión de memoria:** Los pesos y el KV-Cache se asignan en los 8 MB de **OPI PSRAM** (`ps_malloc`), mientras que los buffers calientes de activación se mantienen ágiles para sostener **~2.5 tok/s**.

---

## 📊 Benchmarks Oficiales

### A. Compatibilidad en 8 MB OPI PSRAM (ESP32-S3 N16R8)

| Modelo / Variante | Formato | Tamaño archivo | KV-Cache (`float32`) | PSRAM estimada total | ¿Cabe en 8 MB? |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **`lyrion_x_q4.bin`** (Lyrion-X 8.56M) ⭐ | `OSOB` (`Q4_0`) | **4.94 MiB** | 1.50 MiB (`seq=256`, GQA 6/2) | **~6.57 MiB** | ✅ **Sí** (~1.43 MiB libres) |
| **`oso_es_q4.bin`** (Oso ~7M) | `OSOB` (`Q4_0`) | **4.05 MiB** | ~2.23 MiB (con buffers) | **~6.28 MiB** | ✅ **Sí** (~1.72 MiB libres) |
| `lyrion_x_final_q5_k_m.gguf` | `GGUF` (`Q5_K_M`) | 6.70 MiB | 1.50 MiB | ~8.20+ MiB | ❌ **No** *(ideal para Android/PC)* |
| `lyrion_x_final_q8_0.gguf` | `GGUF` (`Q8_0`) | 8.73 MiB | 1.50 MiB | ~10.23+ MiB | ❌ **No** *(ideal para Android/PC)* |
| `lyrion_x_final_f16.gguf` | `GGUF` (`F16`) | 16.38 MiB | 1.50 MiB | ~17.88+ MiB | ❌ **No** *(referencia PC)* |

### B. Calidad de Lenguaje — Lyrion-X V6.2 (8.56M, Wikipedia ES Holdout)
| Métrica | Resultado | Nota |
| :--- | :---: | :--- |
| **Token Perplexity** (`vocab=2048`) | **22.08** | Medido sobre artículos de Wikipedia en español |
| **Bits-Per-Byte (BPB)** | **1.751** | Menor es mejor (independiente del vocabulario) |
| **Byte Perplexity (`byte_ppl`)** | **3.366** | Comparable con modelos del *Tiny-ML Leaderboard* |

### C. Precisión Matemática — Lyrion-X V6.2 (120 problemas, 100% Red Neuronal, `temp=0.0`)
| Categoría | Exact Match | Observación |
| :--- | :---: | :--- |
| **Sumas de 2 dígitos (con acarreo)** | **100.0%** (40/40) | Razonamiento real vía *Scratchpad* dígito a dígito |
| **Tablas 0–12 (suma/multiplicación)** | **65.0%** | Memoria directa sin *Scratchpad* |
| **Combinadas (`a x b / c`)** | **57.5%** | Sensible a errores de tabla en el Paso 1 |
| **PROMEDIO GLOBAL MATH** | **74.2%** | Sin calculadora ni *tool-calling* externo |

### D. Índice Anti-Perico (10 ejecuciones idénticas, `temp=0.6`)
| Modo | Respuestas Únicas | Diversidad (`Distinct-2`) |
| :--- | :---: | :---: |
| **Cuentos** (`"cuentame un cuento corto"`) | **100.0%** | **71.6%** |
| **Chat** (`"hola, hoy tuve un día muy pesado"`) | **100.0%** | **89.4%** |

---

## 🤖 Modelos de IA disponibles en este repositorio

### 1. **Lyrion-X (8.56M) — Modelo General** ⭐ *(Por defecto)*
- **Sketch:** `LyrionX_ESP32S3_Serial/LyrionX_ESP32S3_Serial.ino`
- **Formato de prompt:** `Tú: {mensaje}\nLyrion:` (`BOS = 2`, `EOS = 3`)
- **Descarga `.bin` para ESP32-S3 (`4.94 MiB`):** [`lyrion_x_q4.bin`](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/LyrionX_ESP32S3_Serial/model_data/lyrion_x_q4.bin)
- **Versiones GGUF para PC / Android (`F16`, `Q8_0`, `Q5_K_M`):** [Descargar en Hugging Face](https://huggingface.co/TU_USUARIO/Lyrion-X-8.5M-ES-GGUF)

### 2. **Oso (~7M) — Complemento Especializado**
- **Sketch:** `Oso_ESP32S3_Serial/Oso_ESP32S3_Serial.ino`
- **Formato de prompt:** `Tú: {mensaje}\nOso:` (`BOS = 1`, `EOS = 2`)
- **Descarga `.gguf` original (`4.07 MiB`):** [`oso_es_general_q4.gguf`](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/oso_es_general_q4.gguf)
- **Descarga `.bin` para ESP32-S3 (`4.05 MiB`):** [`oso_es_q4.bin`](https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish/raw/main/Oso_ESP32S3_Serial/model_data/oso_es_q4.bin)

---

## 🗺️ Roadmap: Próximos Modelos Especializados

Al dedicar el 100% de los **8.56M de parámetros** (`~4.94 MiB` en `Q4_0`) a una sola tarea en lugar de repartirlos entre múltiples habilidades, el rendimiento en el ESP32-S3 escala drásticamente. Además de **Lyrion-X** (general) y **Oso** (conversacional), están en desarrollo dos modelos especializados:

1. **`Lyrion-Math` (Especialista en Matemáticas Scratchpad para Calculadora Offline — En desarrollo):**
   - 100% enfocado en razonamiento matemático paso a paso (tablas `0–12`, sumas y restas de 2 y 3 dígitos con acarreo/préstamo, operaciones combinadas y álgebra lineal básica).
   - Diseñado para correr en hardware embebido y calculadoras inteligentes con ESP32-S3, con el objetivo de superar el **95%+ de precisión global** en red neuronal pura sin calculadora externa.
2. **`Lyrion-Control` (Control IoT: Español natural → Comandos JSON — En planeación):**
   - Traductor *offline* de instrucciones en español natural a salidas JSON estructuradas para controlar GPIOs, relés, sensores o servos directamente desde el ESP32-S3 sin Wi-Fi ni asistentes en la nube.
   - Ejemplo: `"prende la luz de la sala 5 minutos"` → `{"cmd": "gpio", "target": "sala", "state": 1, "min": 5}`.

---

## 📁 Estructura del repositorio

```text
├── README.md
├── LICENSE                           # Apache 2.0
├── oso_es_general_q4.gguf            # Modelo Oso original (Q4_0, 4.07 MiB)
├── convert_gguf.py                   # Conversor puro Python (Q4_0 / F16 -> OSOB .bin)
├── inspect_gguf.py                   # Inspector de metadatos y tensores GGUF
├── LyrionX_ESP32S3_Serial/           # ⭐ Sketch por defecto (Lyrion-X general)
│   ├── LyrionX_ESP32S3_Serial.ino
│   ├── oso_engine.h / oso_engine.cpp # Motor Llama Q4_0xQ8_0 + BPE + Dual-Core
│   ├── partitions.csv                # Tabla 16 MB (partición 'model' 8 MB en 0x410000)
│   ├── 1_SUBIR_MODELO_FLASH.bat      # Flasheo Windows con esptool (1 clic)
│   ├── 2_ABRIR_EN_ARDUINO.bat
│   ├── LEEME_WINDOWS.txt
│   └── model_data/lyrion_x_q4.bin    # 4.94 MiB
├── Oso_ESP32S3_Serial/               # Complemento especializado (Oso)
│   └── ... (misma estructura con model_data/oso_es_q4.bin)
└── docs/
    ├── images/                       # Portada, fotos de placa y 9 capturas de Arduino IDE
    └── videos/                       # Demos mudas MP4 + previews GIF
```

---

## 🩺 Solución de problemas frecuentes

- **Bucle de reinicios (`load partition table error!`, `exceeds flash chip size 0x400000`):** en Arduino IDE pon **Flash Size: `16MB (128Mb)`** y **Flash Mode: `DIO 80MHz`**, cierra el Monitor Serie y vuelve a subir el sketch.
- **`[ERROR] No se detectó PSRAM suficiente`:** cambia **Herramientas → PSRAM → `OPI PSRAM`** (no `Disabled` ni `QSPI`) y vuelve a subir.
- **`Acceso denegado` en puerto COM:** cierra la pestaña del **Monitor Serie** antes de subir el firmware o ejecutar `1_SUBIR_MODELO_FLASH.bat`.
- **Puerto Serial mudo:** si conectas al puerto **UART**, usa **`USB CDC On Boot: Disabled`**; si conectas al **USB-OTG nativo**, usa **`Enabled`**.

---

## 🔧 Convertir tu propio modelo GGUF (`Q4_0` o `F16`)

```bash
python3 inspect_gguf.py tu_modelo.gguf
python3 convert_gguf.py tu_modelo.gguf LyrionX_ESP32S3_Serial/model_data/mi_modelo_q4.bin
```
*(No requiere instalar `gguf` ni `numpy`; funciona con Python 3 estándar).*

---

## ⚠️ Limitaciones honestas

Este es un proyecto de ingeniería y demostración de **TinyML / Edge AI** en 7M–8.56M de parámetros:
- **Sin conocimiento enciclopédico:** Con menos de 5 MB de pesos no almacena hechos del mundo, historia ni ciencia compleja; ante preguntas fuera de dominio puede divagar o caer en estilo narrativo.
- **Contexto corto:** Máximo `256` tokens en Lyrion-X y `128` en Oso (ideal para turnos cortos).
- **Tramas largas:** En cuentos de más de 4–5 oraciones puede mezclar personajes por el límite físico de `hidden_size=288`.

---

## ❓ Preguntas Frecuentes (FAQ)

**¿Se puede correr un LLM en español 100% offline en un ESP32-S3?**
Sí. Con un **ESP32-S3 N16R8** (16 MB Flash + 8 MB OPI PSRAM), cuantización `Q4_0` y el motor dual-core `oso_engine.cpp` incluido en este repositorio, puedes ejecutar modelos Llama en español de 7M–8.56M parámetros a ~2.5 tokens/s sin Wi-Fi ni librerías externas.

**¿Qué placas ESP32-S3 son compatibles?**
Cualquier placa **ESP32-S3 N16R8** (16 MB Flash, 8 MB **OPI PSRAM**), como DevKitC-1 N16R8 y clones equivalentes. No funciona en placas sin PSRAM o con solo 2 MB/4 MB de PSRAM porque los pesos (`4.05–4.94 MiB`) + KV-Cache (`1.5–2.2 MiB`) requieren **~6.3–6.6 MiB** de PSRAM total.

**¿Cuál es la diferencia entre `LyrionX_ESP32S3_Serial` y `Oso_ESP32S3_Serial`?**
- **`LyrionX_ESP32S3_Serial/`** *(recomendado / por defecto)*: modelo general **Lyrion-X (8.56M)** entrenado con matemáticas *Scratchpad* (100% en sumas de 2 dígitos con `/temp 0.0`), cuentos únicos y conversación en español.
- **`Oso_ESP32S3_Serial/`**: complemento especializado **Oso (~7M)** más ligero (`4.05 MiB`), enfocado en conversación directa.

**¿Puedo usar modelos `.gguf` propios en lugar de los incluidos?**
Sí. Si tu modelo es arquitectura Llama cuantizado en `Q4_0` o `F16` con normas `F32` y tokenizador SentencePiece BPE, conviértelo con `convert_gguf.py` y flashea el `.bin` resultante en `0x410000`.

---

## ⭐ Citar / Apoyar el proyecto

Si este proyecto te ayudó a ejecutar **Edge AI / TinyML / LLMs en español en ESP32-S3**, deja una estrella en el repositorio: **https://github.com/kevinmm44z/esp32-s3-offline-llm-spanish**.
