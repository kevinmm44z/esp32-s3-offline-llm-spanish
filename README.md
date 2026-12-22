---
language:
- es
license: apache-2.0
tags:
- llama
- tinyml
- edge-ai
- esp32
- gguf
- scratchpad
- spanish
- small-language-model
datasets:
- robrenaud/multilingual_tinystories
- mariagrandury/SpanishCasualChat
- OpenAssistant/oasst2
- OpenAssistant/oasst1
---

# Lyrion-X (8.56M) — Nano-LLM en Español para Edge AI y ESP32-S3

**Lyrion-X** es un modelo de lenguaje pequeño (*Nano-LLM*) de **8.56 millones de parámetros** basado en arquitectura `LlamaForCausalLM`, entrenado desde cero en español y cuantizado a **GGUF** (`6.70 MB` en `Q5_K_M`) para correr 100% *offline* en hardware con recursos extremos como el **ESP32-S3 (8 MB PSRAM)**, Android o PCs modestas.

El objetivo del proyecto no es competir con modelos masivos de miles de millones de parámetros, sino demostrar empíricamente hasta dónde se puede llevar una red neuronal pura de `< 7 MB` combinando **razonamiento aritmético paso a paso (*Scratchpad*)**, **generación creativa no repetitiva (anti-perico)** y **conversación básica en español** sin depender de reglas fijas ni APIs externas.

---

## 1. Especificaciones Técnicas

| Parámetro | Valor |
| :--- | :--- |
| **Arquitectura** | `LlamaForCausalLM` (entrenado desde cero) |
| **Parámetros totales** | **8.56M** |
| **Dimensión oculta (`hidden_size`)** | 288 |
| **Ventana de contexto (`n_ctx`)** | 256 tokens |
| **Tokenizador** | SentencePiece propio (vocabulario de **2,048 tokens** optimizado para español) |
| **Idioma** | Español (`es`) |
| **Ejecución** | 100% Offline (PyTorch / `llama.cpp` / GGUF) |
| **Versión documentada** | **SFT V6.2** |

### Variantes GGUF Disponibles

| Archivo | Cuantización | Tamaño | Uso recomendado |
| :--- | :--- | :---: | :--- |
| `lyrion_x_final_f16.gguf` | `F16` | **16.38 MB** | Referencia sin pérdida / evaluación en PC |
| `lyrion_x_final_q8_0.gguf` | `Q8_0` | **8.73 MB** | Android / PC / máxima fidelidad cuantizada |
| `lyrion_x_final_q5_k_m.gguf` | `Q5_K_M` | **6.70 MB** | **ESP32-S3 (8 MB PSRAM)** y sistemas embebidos |

---

## 2. Metodología y Evolución del Entrenamiento (V1 → V6.2)

El desarrollo siguió un proceso iterativo documentado para resolver los tres problemas clásicos de los modelos sub-10M: **alucinación aritmética**, **efecto "perico" (memorización de plantillas fijas)** y **muletillas robóticas de asistente**.

1. **Pre-entrenamiento base:** Entrenamiento causal desde cero sobre texto en español con tokenizador SentencePiece de 2,048 tokens (`lyrion_spm_pretrain_2048.model`).
2. **SFT V1–V4 (Dominio de Aritmética Pura):** Se comprobó que una red de 8.56M falla al predecir sumas de dos dígitos de golpe, pero alcanza **precisión algorítmica** si se entrena con *Scratchpad* explícito dígito a dígito (`Unidades -> Acarreo -> Decenas -> Resultado`). En V4 alcanzó `eval_loss = 0.0027`.
3. **SFT V5–V6.0 (Eliminación del "Modo Perico"):** Se descartaron datasets con respuestas fijas repetidas y se migró a cuentos 100% únicos (*TinyStories* en español) combinados con muestreo controlado (`temperature > 0` en modo creativo, `temperature = 0.0` en matemáticas).
4. **SFT V6.1 (Integración de 3 Pilares):** Se incorporó conversación real en español (`OpenAssistant/oasst1`), logrando 4/4 en pruebas matemáticas y cuentos únicos, pero con sesgo hacia muletillas genéricas (*"¿En qué puedo ayudarte hoy?"*).
5. **SFT V6.2 (Pulido Final — Versión Publicada):**
   * Se filtraron explícitamente muletillas de asistente (*"como modelo de lenguaje"*, *"en qué puedo ayudarte"*, etc.).
   * Se balanceó la proporción de tokens reduciendo cuentos a 2,000 ejemplos únicos para evitar que dominaran el modo conversación.
   * Se integraron diálogos casuales (`SpanishCasualChat`) y turnos limpios de `oasst2`.

---

## 3. Composición del Dataset SFT V6.2 (12,007 ejemplos)

Todos los ejemplos pasan por un filtro estricto de longitud real en tokens (`<= 256` tokens incluyendo prompt y `EOS`) para evitar truncamientos.

| Pilar | Fuente | Ejemplos | Objetivo |
| :--- | :--- | :---: | :--- |
| **1. Matemáticas Scratchpad** | Generador propio (Tablas `0–12`, divisiones exactas, sumas 2 dígitos con acarreo, combinadas `a x b / c`) | **6,207** | Razonamiento paso a paso 100% neuronal |
| **2. Cuentos Únicos** | `robrenaud/multilingual_tinystories` (filtrado ES, 110–380 chars, deduplicado) | **2,000** | Generalización narrativa sin repetir plantillas |
| **3. Conversación Real** | `mariagrandury/SpanishCasualChat` + `OpenAssistant/oasst2` + `oasst1` (sin muletillas) | **3,800** | Diálogo fluido y variado en español |

### Hiperparámetros de Entrenamiento (V6.2)
* **Épocas:** 5 (mejor checkpoint seleccionado automáticamente en **Época 3** con `Validation Loss = 1.2535`).
* **Batch size:** 32 | **Learning Rate:** `5e-4` (scheduler `cosine`, `warmup_steps = 60`).
* **Regularización:** `weight_decay = 0.02`, `max_grad_norm = 1.0`, `FP16`.

---

## 4. Benchmarks Oficiales y Reproducibles

Evaluación ejecutada sobre el modelo final **Lyrion-X V6.2 (8.56M)** en GPU CUDA (FP16) y validación comparativa en CPU sobre los 3 archivos `.gguf`.

### A. Calidad de Lenguaje (Wikipedia ES Holdout — texto no visto)
| Métrica | Resultado | Nota |
| :--- | :---: | :--- |
| **Token Perplexity** (`vocab=2048`) | **22.08** | Medido sobre artículos de Wikipedia en español |
| **Bits-Per-Byte (BPB)** | **1.751** | Menor es mejor (independiente del vocabulario) |
| **Byte Perplexity (`byte_ppl`)** | **3.366** | Comparable con modelos del *Tiny-ML Leaderboard* |

### B. Precisión Matemática (120 problemas aleatorios, 100% Red Neuronal, `temp=0.0`)
| Categoría | Exact Match | Observación |
| :--- | :---: | :--- |
| **Sumas de 2 dígitos (con acarreo)** | **100.0%** (40/40) | Demuestra aprendizaje real del algoritmo vía *Scratchpad* |
| **Tablas 0–12 (suma/multiplicación)** | **65.0%** | Memoria directa sin *Scratchpad* |
| **Combinadas (`a x b / c`)** | **57.5%** | Sensible a errores de tabla en el Paso 1 |
| **PROMEDIO GLOBAL MATH** | **74.2%** | Sin calculadora ni *tool-calling* externo |

### C. Índice Anti-Perico (10 ejecuciones idénticas del mismo prompt, `temp=0.6`)
| Modo | Respuestas Únicas | Diversidad (`Distinct-2`) |
| :--- | :---: | :--- |
| **Cuentos** (`"cuentame un cuento corto"`) | **100.0%** | **71.6%** |
| **Chat** (`"hola, hoy tuve un día muy pesado"`) | **100.0%** | **89.4%** |

### D. Velocidad y Latencia
* **PyTorch CUDA (FP16):** `42.3 tokens/seg`.
* **GGUF en CPU (`llama-cpp-python`):**
  * `Q5_K_M` (6.70 MB): `161 ms – 528 ms` por respuesta completa.
  * `Q8_0` (8.73 MB): `213 ms – 645 ms` por respuesta completa.

---

## 5. Formato de Prompt y Uso Recomendado

El modelo fue entrenado con el siguiente formato exacto (con `BOS = 2` y `EOS = 3`):

```text
Tú: {mensaje del usuario}
Lyrion:
```

---

## 6. Implementación en ESP32-S3 N16R8 (2 sketches listos para Arduino IDE)

El repositorio incluye **dos carpetas autocontenidas** listas para abrir con doble clic en Arduino IDE:

| Carpeta / Sketch | Rol | Modelo Flash (`0x410000`) | Tamaño `.bin` | PSRAM libre aprox. |
| :--- | :--- | :--- | :---: | :---: |
| **`LyrionX_ESP32S3_Serial/`** ⭐ *(Por defecto)* | **Modelo general en español** (chat, cuentos y matemáticas *Scratchpad*) | `model_data/lyrion_x_q4.bin` | **4.94 MiB** | ~1.43 MiB |
| **`Oso_ESP32S3_Serial/`** *(Complemento)* | **Modelo especializado** (conversación cálida y directa en español) | `model_data/oso_es_q4.bin` | **4.05 MiB** | ~1.72 MiB |

### Descarga de archivos incluidos en el repo
- **Lyrion-X `Q4_0` `.bin` para ESP32-S3 (`4.94 MiB`)**: [`LyrionX_ESP32S3_Serial/model_data/lyrion_x_q4.bin`](https://github.com/kevinmm44z/llm_esp32-ai_espanol/raw/main/LyrionX_ESP32S3_Serial/model_data/lyrion_x_q4.bin)
- **Oso `.gguf` original (`4.07 MiB`)**: [`oso_es_general_q4.gguf`](https://github.com/kevinmm44z/llm_esp32-ai_espanol/raw/main/oso_es_general_q4.gguf)
- **Oso `.bin` para ESP32-S3 (`4.05 MiB`)**: [`Oso_ESP32S3_Serial/model_data/oso_es_q4.bin`](https://github.com/kevinmm44z/llm_esp32-ai_espanol/raw/main/Oso_ESP32S3_Serial/model_data/oso_es_q4.bin)

### Compatibilidad con los 8 MB de OPI PSRAM del ESP32-S3 N16R8

| Modelo / Variante | Formato | Tamaño archivo | KV-Cache (`float32`) | PSRAM estimada total | ¿Cabe en 8 MB PSRAM? |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **`oso_es_q4.bin`** (Oso ~7M) | `OSOB` (`Q4_0`) | **4.05 MiB** | ~2.23 MiB (con buffers) | **~6.28 MiB** | ✅ **Sí** (~1.72 MiB libres) |
| **`lyrion_x_q4.bin`** (Lyrion-X 8.56M) | `OSOB` (`Q4_0`) | **4.94 MiB** | 1.50 MiB (`seq=256`, GQA 6/2) | **~6.57 MiB** | ✅ **Sí** (~1.43 MiB libres) |
| `lyrion_x_final_q5_k_m.gguf` | `GGUF` (`Q5_1`/`Q8_0`) | 6.70 MiB | 1.50 MiB | ~8.20+ MiB | ❌ **No** (excede 8 MB con KV-Cache) |
| `lyrion_x_final_q8_0.gguf` | `GGUF` (`Q8_0`) | 8.73 MiB | 1.50 MiB | ~10.23+ MiB | ❌ **No** |
| `lyrion_x_final_f16.gguf` | `GGUF` (`F16`) | 16.38 MiB | 1.50 MiB | ~17.88+ MiB | ❌ **No** |

> **Nota sobre Lyrion-X `Q4_0`:** `convert_gguf.py` cuantiza automáticamente `lyrion_x_final_f16.gguf` a `Q4_0` (formato plano `OSOB` compatible con `oso_engine.cpp`), y el motor detecta automáticamente los tokens especiales `type == 4` (`Tú:`, `Lyrion:`) y el nombre del asistente (`Lyrion:` vs `Oso:`).
>
> **Validación de `lyrion_x_q4.bin` en PC (`validate_bin.py`):**
> - `Tú: hola` → `Lyrion: Hola, ¿Cómo estás?`
> - `Tú: 23 + 48` (`temp=0.0`) → `Lyrion: Unidades: 3+8=11 (queda 1, llevo 1). Decenas: 2+4+1=7. Resultado: ...` *(razonamiento Scratchpad preservado tras cuantizar a `Q4_0`)*

### Ajustes obligatorios en Arduino IDE (`Herramientas`)
- **Placa (Board):** `ESP32S3 Dev Module`
- **Flash Size:** `16MB (128Mb)` *(obligatorio; si se deja en 4MB dará `load partition table error!`)*
- **Flash Mode:** `DIO 80MHz` *(recomendado en N16R8; `QIO` puede provocar reinicios en algunos módulos)*
- **PSRAM:** `OPI PSRAM` *(obligatorio para los 8 MB OPI PSRAM)*
- **Partition Scheme:** `Default 4MB with spiffs` *(Arduino IDE usa automáticamente `partitions.csv` local)*
- **USB CDC On Boot:** `Disabled` (si conectas al puerto **UART**) o `Enabled` (puerto **USB nativo / OTG**)
- **Monitor Serie:** `115200` baudios (`Ambos NL & CR` o `Nueva línea`)

### Flasheo del modelo en Flash (`0x410000`)

Cada carpeta trae su propio script **`1_SUBIR_MODELO_FLASH.bat`** y su propio **`.ino`** (`2_ABRIR_EN_ARDUINO.bat`):

#### Usar **Lyrion-X** *(Por defecto — modelo general)*
1. Abre **`LyrionX_ESP32S3_Serial/LyrionX_ESP32S3_Serial.ino`** (o doble clic en `2_ABRIR_EN_ARDUINO.bat`) y presiona **Subir**.
2. Cierra el Monitor Serie y ejecuta **`LyrionX_ESP32S3_Serial/1_SUBIR_MODELO_FLASH.bat`** (graba `lyrion_x_q4.bin` en `0x410000`).
3. Abre el **Monitor Serie** a **`115200` baudios** (`Ambos NL & CR` o `Nueva línea`).

#### Usar **Oso** *(Complemento especializado)*
1. Abre **`Oso_ESP32S3_Serial/Oso_ESP32S3_Serial.ino`** (o doble clic en `2_ABRIR_EN_ARDUINO.bat`) y presiona **Subir**.
2. Cierra el Monitor Serie y ejecuta **`Oso_ESP32S3_Serial/1_SUBIR_MODELO_FLASH.bat`** (graba `oso_es_q4.bin` en `0x410000`).
3. Abre el **Monitor Serie** a **`115200` baudios** (`Ambos NL & CR` o `Nueva línea`).

#### Comando directo en macOS / Linux (`esptool`)
```bash
# Lyrion-X (por defecto)
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX --baud 921600 \
  write-flash -z 0x410000 LyrionX_ESP32S3_Serial/model_data/lyrion_x_q4.bin

# Oso (complemento especializado)
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX --baud 921600 \
  write-flash -z 0x410000 Oso_ESP32S3_Serial/model_data/oso_es_q4.bin
```

> **Tip para pruebas matemáticas en Lyrion-X:** en el Monitor Serie envía `/temp 0.0` antes de preguntar una suma (ej. `23 + 48`) para obtener el *Scratchpad* determinista; para chat/cuentos usa `/temp 0.45` o `/temp 0.6`.

---

## 📸 Guía visual paso a paso en Arduino IDE

### Paso 1: Abrir el archivo `.ino` (doble clic)
![Abrir el archivo .ino](docs/images/01_abrir_archivo.png)

### Paso 2: Revisar que estén todos los archivos antes de compilar
Verifica que el `.ino`, `oso_engine.cpp`, `oso_engine.h`, `partitions.csv` y `model_data/` estén en la misma carpeta:
![Archivos antes de compilar](docs/images/02_archivos_antes_de_compilar.png)

### Paso 3: Ubicar el menú **Herramientas** en Arduino IDE
![Ubicar botón Herramientas](docs/images/03_ubicar_herramientas.png)

### Paso 4: Comparar la configuración por defecto vs. la correcta para ESP32-S3 N16R8
Por defecto, Arduino IDE suele dejar **`Flash Size: 4MB`** y **`PSRAM: Disabled`** (eso causa errores):
![Herramientas por defecto](docs/images/04_herramientas_por_defecto.png)

### Paso 5: Aplicar la configuración exacta (`16MB`, `DIO 80MHz`, `OPI PSRAM`)
Deja las opciones exactamente así (**`USB CDC On Boot: Disabled`** si usas el puerto UART, **`Flash Mode: DIO 80MHz`**, **`Flash Size: 16MB (128Mb)`**, **`PSRAM: OPI PSRAM`**):
![Herramientas configuradas](docs/images/05_herramientas_configuradas.png)

### Paso 6: Cerrar el Monitor Serie antes de subir
Si el Monitor Serie está abierto, bloqueará el puerto COM/serial:
![Cerrar Monitor Serie](docs/images/06_cerrar_monitor_serie.png)

### Paso 7: Compilar y subir el firmware
Presiona el botón de **Subir (Upload)** y espera a que termine sin errores:
![Compilando y subiendo](docs/images/07_compilando_y_subiendo.png)

### Paso 8: Abrir el Monitor Serie (`115200` baudios)
![Ubicar botón Monitor Serie](docs/images/08_ubicar_monitor_serie.png)

### Paso 9: Escribir tu pregunta y chatear offline
![Dónde escribir en el Monitor Serie](docs/images/09_escribir_en_monitor_serie.png)

*(Próximamente: foto de la placa física **ESP32-S3 N16R8** con el LED RGB parpadeando).*
