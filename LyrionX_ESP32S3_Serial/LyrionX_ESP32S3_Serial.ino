/*
 * LyrionX_ESP32S3_Serial.ino
 * [MODELO POR DEFECTO - USO GENERAL EN ESPAÑOL]
 * Motor de inferencia offline para Lyrion-X (Llama 8.56M Q4_0, Español + Scratchpad)
 * en ESP32-S3 N16R8 (16 MB Flash, 8 MB OPI PSRAM).
 *
 * Ajustes en Arduino IDE 2.x (Herramientas):
 *   - Placa:            ESP32S3 Dev Module
 *   - USB CDC On Boot:  Disabled (puerto UART) / Enabled (puerto USB nativo OTG)
 *   - Flash Mode:       DIO 80MHz
 *   - Flash Size:       16MB (128Mb)
 *   - PSRAM:            OPI PSRAM
 *   - Partition Scheme: Default 4MB with spiffs (usa partitions.csv local automáticamente)
 *
 * Monitor Serie: 115200 baudios, "Ambos NL & CR" o "Nueva línea"
 * Comandos: /temp 0.0 (matemáticas Scratchpad) | /temp 0.6 (chat y cuentos) | /rep <valor> | /info
 */

#include <Arduino.h>
#include <esp_partition.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include "lyrion.h"

// Parámetros de generación por defecto (alineados al benchmark Anti-Perico de Lyrion-X)
static int   g_max_tokens     = 96;
static float g_temperature    = 0.60f;
static float g_top_p          = 0.90f;
static float g_repeat_penalty = 1.15f;

static OsoModel    g_model;
static bool        g_model_ready   = false;
static bool        g_led_state     = false;
static const char* g_assistant_tag = "Lyrion:";

// Pines comunes del LED RGB integrado (WS2812) en placas ESP32-S3 N16R8:
// GPIO 48 (DevKitC-1 v1.0 / clones) y GPIO 38 (DevKitC-1 v1.1).
static void set_rgb_led(uint8_t r, uint8_t g, uint8_t b) {
    rgbLedWrite(48, r, g, b);
    rgbLedWrite(38, r, g, b);
#ifdef RGB_BUILTIN
    if (RGB_BUILTIN != 48 && RGB_BUILTIN != 38) {
        rgbLedWrite(RGB_BUILTIN, r, g, b);
    }
#endif
}

static void detect_assistant_tag() {
    g_assistant_tag = "Lyrion:";
    for (uint32_t i = 0; i < g_model.cfg.vocab_size; i++) {
        if (g_model.vocab[i].type == 4 && strcmp(g_model.vocab[i].text, "Lyrion:") == 0) {
            g_assistant_tag = "Lyrion:";
            return;
        }
    }
    Serial.println("[AVISO] No se encontró el token 'Lyrion:'; usando 'Lyrion:' por defecto.");
}

static void print_memory_info() {
    size_t ps_total  = ESP.getPsramSize();
    size_t ps_free   = ESP.getFreePsram();
    size_t sram_free = ESP.getFreeHeap();
    Serial.printf("PSRAM total: %.2f MB | PSRAM libre: %.2f MB | SRAM libre: %u KB\n",
                  ps_total / (1024.0f * 1024.0f),
                  ps_free / (1024.0f * 1024.0f),
                  (unsigned)(sram_free / 1024));
}

static bool load_model_from_flash() {
    if (!psramFound() || ESP.getPsramSize() < 6 * 1024 * 1024) {
        Serial.println("\n[ERROR] No se detectó PSRAM suficiente (se requieren 8 MB OPI PSRAM).");
        Serial.println("Revisa en Arduino IDE -> Herramientas:");
        Serial.println("  PSRAM: \"OPI PSRAM\"");
        Serial.println("  Flash Size: \"16MB (128Mb)\"");
        Serial.println("  Flash Mode: \"DIO 80MHz\"");
        return false;
    }

    const esp_partition_t* part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "model");

    if (!part) {
        Serial.println("\n[ERROR] No se encontró la partición 'model' en la Flash.");
        Serial.println("Asegúrate de que partitions.csv esté en la misma carpeta del .ino");
        Serial.println("y de haber seleccionado Flash Size: 16MB (128Mb) en Arduino IDE.");
        return false;
    }

    OsoHeader hdr;
    if (esp_partition_read(part, 0, &hdr, sizeof(OsoHeader)) != ESP_OK) {
        Serial.println("\n[ERROR] Fallo al leer la cabecera de la partición 'model'.");
        return false;
    }

    if (hdr.magic != OSO_MAGIC || hdr.version != OSO_VERSION ||
        hdr.total_size == 0 || hdr.total_size > part->size) {
        Serial.println("\n[ERROR] No hay un modelo válido grabado en la partición 'model' (offset 0x410000).");
        Serial.println("Ejecuta primero 1_SUBIR_MODELO_FLASH.bat en esta carpeta para grabar lyrion_x_q4.bin.");
        return false;
    }

    Serial.printf("PSRAM total: %.2f MB\n", ESP.getPsramSize() / (1024.0f * 1024.0f));
    Serial.printf("PSRAM libre antes de cargar modelo: %.2f MB\n",
                  ESP.getFreePsram() / (1024.0f * 1024.0f));

    uint8_t* blob = (uint8_t*)oso_alloc(hdr.total_size);
    if (!blob) {
        Serial.printf("\n[ERROR] ps_malloc(%u) falló. PSRAM insuficiente.\n", (unsigned)hdr.total_size);
        return false;
    }

    Serial.printf("Cargando modelo desde partición Flash '%s' (%.2f MB)...\n",
                  part->label, hdr.total_size / (1024.0f * 1024.0f));

    const size_t chunk = 65536;
    size_t offset = 0;
    while (offset < hdr.total_size) {
        size_t to_read = hdr.total_size - offset;
        if (to_read > chunk) to_read = chunk;
        if (esp_partition_read(part, offset, blob + offset, to_read) != ESP_OK) {
            Serial.println("\n[ERROR] Error leyendo pesos desde Flash.");
            oso_free(blob);
            return false;
        }
        offset += to_read;
        vTaskDelay(1);
    }

    if (!oso_init_from_buffer(&g_model, blob, hdr.total_size)) {
        Serial.println("\n[ERROR] Fallo al inicializar el motor de inferencia (oso_init_from_buffer).");
        oso_free(blob);
        return false;
    }

    detect_assistant_tag();

    Serial.printf("Modelo cargado correctamente desde Flash (%u capas, dim=%u, vocab=%u, tag=%s).\n",
                  (unsigned)g_model.cfg.n_layers,
                  (unsigned)g_model.cfg.dim,
                  (unsigned)g_model.cfg.vocab_size,
                  g_assistant_tag);
    if (strcmp(g_assistant_tag, "Lyrion:") != 0) {
        Serial.println("[AVISO] El modelo en Flash no es Lyrion-X. Ejecuta 1_SUBIR_MODELO_FLASH.bat para grabar lyrion_x_q4.bin.");
    }
    Serial.printf("PSRAM libre después de cargar modelo: %.2f MB\n",
                  ESP.getFreePsram() / (1024.0f * 1024.0f));
    return true;
}

static bool stream_callback(const char* piece, int /*token_id*/, void* /*user_data*/) {
    Serial.print(piece);
    g_led_state = !g_led_state;
    if (g_led_state) {
        set_rgb_led(0, 28, 45);  // Azul/cian al generar cada token
    } else {
        set_rgb_led(0, 0, 0);
    }
    return true;
}

static void handle_command(const String& cmd) {
    if (cmd.startsWith("/temp ")) {
        float val = cmd.substring(6).toFloat();
        if (val >= 0.0f && val <= 2.0f) {
            g_temperature = val;
            Serial.printf("[Config] Temperatura actualizada a %.2f\n", g_temperature);
        } else {
            Serial.println("[Config] Valor inválido. Usa /temp <0.0 - 2.0>");
        }
    } else if (cmd.startsWith("/rep ")) {
        float val = cmd.substring(5).toFloat();
        if (val >= 1.0f && val <= 2.0f) {
            g_repeat_penalty = val;
            Serial.printf("[Config] repeat_penalty actualizado a %.2f\n", g_repeat_penalty);
        } else {
            Serial.println("[Config] Valor inválido. Usa /rep <1.0 - 2.0>");
        }
    } else if (cmd == "/info") {
        Serial.println("--- INFO DEL SISTEMA ---");
        print_memory_info();
        Serial.printf("Parámetros: max_tokens=%d | temp=%.2f | top_p=%.2f | repeat_penalty=%.2f\n",
                      g_max_tokens, g_temperature, g_top_p, g_repeat_penalty);
        if (g_model_ready) {
            Serial.printf("Modelo: dim=%u, hidden=%u, layers=%u, heads=%u/%u, seq=%u, vocab=%u, tag=%s\n",
                          (unsigned)g_model.cfg.dim, (unsigned)g_model.cfg.hidden_dim,
                          (unsigned)g_model.cfg.n_layers, (unsigned)g_model.cfg.n_heads,
                          (unsigned)g_model.cfg.n_kv_heads, (unsigned)g_model.cfg.seq_len,
                          (unsigned)g_model.cfg.vocab_size, g_assistant_tag);
        }
        Serial.println("------------------------");
    } else {
        Serial.println("[Comandos] /temp <valor>  |  /rep <valor>  |  /info");
    }
}

void setup() {
    Serial.begin(115200);
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0) < 3000) {
        delay(10);
    }
    delay(300);

    Serial.println();
    Serial.println("=== LYRION-X IA OFFLINE (ESP32-S3 | MODELO GENERAL) ===");

    g_model_ready = load_model_from_flash();
    if (!g_model_ready) {
        set_rgb_led(40, 0, 0);  // Rojo si hubo error
        Serial.println("Sistema detenido. Corrige el problema y reinicia la placa.");
        return;
    }

    // Semilla aleatoria real por hardware para evitar respuestas idénticas tras cada reinicio
    uint64_t seed = ((uint64_t)esp_random() << 32) ^ (uint64_t)esp_random() ^ (uint64_t)micros();
    g_model.rng_state = (seed != 0) ? seed : 123456789ULL;

    // Destello verde breve indicando que el modelo cargó bien
    set_rgb_led(0, 40, 0);
    delay(250);
    set_rgb_led(0, 0, 0);

    Serial.println();
    Serial.println("Tip: usa /temp 0.0 para matemáticas (Scratchpad) y /temp 0.6 para chat y cuentos.");
    Serial.println("Escribe tu pregunta y presiona Enter:");
}

void loop() {
    if (!g_model_ready) {
        delay(1000);
        return;
    }

    if (!Serial.available()) {
        delay(10);
        return;
    }

    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) {
        return;
    }

    if (line.startsWith("/")) {
        handle_command(line);
        Serial.println();
        return;
    }

    Serial.print("Tú: ");
    Serial.println(line);
    Serial.print(g_assistant_tag);
    Serial.print(" ");

    String prompt = "Tú: " + line + "\n" + String(g_assistant_tag);

    OsoGenParams params;
    params.max_tokens     = g_max_tokens;
    params.temperature    = g_temperature;
    params.top_p          = g_top_p;
    // En /temp 0.0 (matemáticas) desactivamos repeat_penalty para no penalizar dígitos repetidos
    params.repeat_penalty = (g_temperature > 0.0f) ? g_repeat_penalty : 1.0f;
    params.stop_str1      = "Tú:";
    params.stop_str2      = "\n";

    int n_gen = 0;
    g_led_state = true;
    set_rgb_led(25, 0, 40);  // Morado mientras procesa el prompt
    unsigned long start_ms = millis();
    oso_generate(&g_model, prompt.c_str(), &params, stream_callback, nullptr, &n_gen);
    unsigned long elapsed_ms = millis() - start_ms;
    set_rgb_led(0, 0, 0);    // Apagar LED al terminar la respuesta

    float elapsed_s = elapsed_ms / 1000.0f;
    float tok_s = (elapsed_s > 0.001f) ? (n_gen / elapsed_s) : 0.0f;
    float ps_free_mb = ESP.getFreePsram() / (1024.0f * 1024.0f);

    Serial.println();
    Serial.printf("[Velocidad: %.2f tok/s | Tiempo: %.1fs | PSRAM libre: %.2f MB]\n\n",
                  tok_s, elapsed_s, ps_free_mb);
}
