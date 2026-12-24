#include "lyrion.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#endif

// ---------------------------------------------------------------------------
// Memory allocation helpers (PSRAM on ESP32-S3, standard malloc on PC)
// ---------------------------------------------------------------------------
void* oso_alloc(size_t bytes) {
#ifdef ARDUINO
    void* p = ps_malloc(bytes);
    if (!p) {
        p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    return p;
#else
    return malloc(bytes);
#endif
}

void oso_free(void* ptr) {
    if (ptr) free(ptr);
}

// ---------------------------------------------------------------------------
// Fast IEEE 754 float16 -> float32 conversion
// ---------------------------------------------------------------------------
static inline float fp16_to_fp32(uint16_t h) {
    uint32_t sign = (uint32_t)(h & 0x8000u) << 16;
    uint32_t exp  = (h >> 10) & 0x1Fu;
    uint32_t mant = h & 0x03FFu;
    uint32_t res;

    if (exp == 0) {
        if (mant == 0) {
            res = sign;
        } else {
            // Subnormal
            exp = 1;
            while ((mant & 0x0400u) == 0) {
                mant <<= 1;
                exp--;
            }
            mant &= 0x03FFu;
            res = sign | ((exp + 112u) << 23) | (mant << 13);
        }
    } else if (exp == 31) {
        res = sign | 0x7F800000u | (mant << 13);
    } else {
        res = sign | ((exp + 112u) << 23) | (mant << 13);
    }

    float out;
    memcpy(&out, &res, sizeof(out));
    return out;
}

// ---------------------------------------------------------------------------
// Q8_0 activation quantization & Q4_0 x Q8_0 dot product
// ---------------------------------------------------------------------------
static void quantize_row_q8_0(const float* x, OsoBlockQ8_0* y, int n) {
    const int nb = n / 32;
    for (int i = 0; i < nb; i++) {
        const float* xb = x + i * 32;
        float amax = 0.0f;
        for (int j = 0; j < 32; j++) {
            float v = fabsf(xb[j]);
            if (v > amax) amax = v;
        }
        float d = amax / 127.0f;
        float id = (d != 0.0f) ? (127.0f / amax) : 0.0f;
        y[i].d = d;
        for (int j = 0; j < 32; j++) {
            int q = (int)roundf(xb[j] * id);
            if (q > 127) q = 127;
            if (q < -127) q = -127;
            y[i].qs[j] = (int8_t)q;
        }
    }
}

static inline float vec_dot_q4_0_q8_0(const OsoBlockQ4_0* __restrict w,
                                      const OsoBlockQ8_0* __restrict x,
                                      int nb) {
    float sumf = 0.0f;
    for (int i = 0; i < nb; i++) {
        const uint8_t* __restrict qs = w[i].qs;
        const int8_t*  __restrict qx = x[i].qs;
        int32_t sumi = 0;

        for (int j = 0; j < 16; j++) {
            uint8_t b = qs[j];
            int32_t w0 = (int32_t)(b & 0x0F) - 8;
            int32_t w1 = (int32_t)(b >> 4)   - 8;
            sumi += w0 * (int32_t)qx[j];
            sumi += w1 * (int32_t)qx[j + 16];
        }
        sumf += fp16_to_fp32(w[i].d) * x[i].d * (float)sumi;
    }
    return sumf;
}

static void dequantize_row_q4_0(const OsoBlockQ4_0* w, float* out, int n) {
    const int nb = n / 32;
    for (int i = 0; i < nb; i++) {
        float d = fp16_to_fp32(w[i].d);
        const uint8_t* qs = w[i].qs;
        float* y = out + i * 32;
        for (int j = 0; j < 16; j++) {
            uint8_t b = qs[j];
            y[j]      = ((int32_t)(b & 0x0F) - 8) * d;
            y[j + 16] = ((int32_t)(b >> 4)   - 8) * d;
        }
    }
}

// ---------------------------------------------------------------------------
// Dual-core matmul acceleration on ESP32-S3
// ---------------------------------------------------------------------------
static void matmul_range(float* out, const OsoBlockQ4_0* w, const OsoBlockQ8_0* qx,
                         int in_dim, int r_start, int r_end) {
    const int nb = in_dim / 32;
    for (int r = r_start; r < r_end; r++) {
        out[r] = vec_dot_q4_0_q8_0(w + (size_t)r * nb, qx, nb);
    }
}

#ifdef ARDUINO
typedef struct {
    float* out;
    const OsoBlockQ4_0* w;
    const OsoBlockQ8_0* qx;
    int in_dim;
    int r_start;
    int r_end;
} MatmulJob;

static TaskHandle_t g_worker_task = nullptr;
static SemaphoreHandle_t g_job_sem = nullptr;
static SemaphoreHandle_t g_done_sem = nullptr;
static volatile MatmulJob g_job;
static volatile bool g_worker_stop = false;

static void esp_matmul_worker(void* arg) {
    (void)arg;
    while (!g_worker_stop) {
        if (xSemaphoreTake(g_job_sem, portMAX_DELAY) == pdTRUE) {
            if (g_worker_stop) break;
            matmul_range(g_job.out, g_job.w, g_job.qx,
                         g_job.in_dim, g_job.r_start, g_job.r_end);
            xSemaphoreGive(g_done_sem);
        }
    }
    vTaskDelete(nullptr);
}

static void ensure_worker_started() {
    if (g_worker_task != nullptr) return;
    g_job_sem  = xSemaphoreCreateBinary();
    g_done_sem = xSemaphoreCreateBinary();
    g_worker_stop = false;
    // Pin worker to Core 0 (Arduino loop() runs on Core 1)
    xTaskCreatePinnedToCore(esp_matmul_worker, "oso_mm", 4096, nullptr, 1, &g_worker_task, 0);
}
#endif

static void matmul_q4_q8(float* out, const OsoBlockQ4_0* w, const float* x,
                         OsoBlockQ8_0* qx, int in_dim, int out_dim) {
    quantize_row_q8_0(x, qx, in_dim);

#ifdef ARDUINO
    if (out_dim >= 128) {
        ensure_worker_started();
        int mid = out_dim / 2;
        g_job.out     = out;
        g_job.w       = w;
        g_job.qx      = qx;
        g_job.in_dim  = in_dim;
        g_job.r_start = 0;
        g_job.r_end   = mid;
        xSemaphoreGive(g_job_sem);

        // Core 1 computes second half concurrently
        matmul_range(out, w, qx, in_dim, mid, out_dim);

        xSemaphoreTake(g_done_sem, portMAX_DELAY);
        return;
    }
#endif
    matmul_range(out, w, qx, in_dim, 0, out_dim);
}

// ---------------------------------------------------------------------------
// Core NN math primitives
// ---------------------------------------------------------------------------
static void rmsnorm(float* out, const float* x, const float* weight, int size, float eps) {
    float ss = 0.0f;
    for (int i = 0; i < size; i++) {
        ss += x[i] * x[i];
    }
    ss = 1.0f / sqrtf(ss / (float)size + eps);
    for (int i = 0; i < size; i++) {
        out[i] = weight[i] * (ss * x[i]);
    }
}

static void softmax(float* x, int size) {
    float max_val = x[0];
    for (int i = 1; i < size; i++) {
        if (x[i] > max_val) max_val = x[i];
    }
    float sum = 0.0f;
    for (int i = 0; i < size; i++) {
        x[i] = expf(x[i] - max_val);
        sum += x[i];
    }
    float inv = 1.0f / sum;
    for (int i = 0; i < size; i++) {
        x[i] *= inv;
    }
}

// ---------------------------------------------------------------------------
// Model initialization & teardown
// ---------------------------------------------------------------------------
bool oso_init_from_buffer(OsoModel* m, uint8_t* raw_blob, size_t blob_size) {
    if (!m || !raw_blob || blob_size < sizeof(OsoHeader)) return false;
    memset(m, 0, sizeof(OsoModel));
    m->raw_blob = raw_blob;
    m->raw_blob_size = blob_size;
    m->rng_state = 123456789ULL;

    memcpy(&m->cfg, raw_blob, sizeof(OsoHeader));
    if (m->cfg.magic != OSO_MAGIC || m->cfg.version != OSO_VERSION) {
        return false;
    }
    if (m->cfg.total_size != blob_size) {
        return false;
    }

    const uint32_t V = m->cfg.vocab_size;
    const uint32_t D = m->cfg.dim;
    const uint32_t H = m->cfg.hidden_dim;
    const uint32_t L = m->cfg.n_layers;
    const uint32_t S = m->cfg.seq_len;
    const uint32_t kv_dim = (D * m->cfg.n_kv_heads) / m->cfg.n_heads;

    uint8_t* ptr = raw_blob + sizeof(OsoHeader);
    uint8_t* end = raw_blob + blob_size;

    // 1. Parse tokenizer
    m->vocab = (OsoToken*)oso_alloc(V * sizeof(OsoToken));
    if (!m->vocab) return false;
    for (int i = 0; i < 256; i++) m->byte_tokens[i] = -1;

    // First pass: measure total string bytes
    uint8_t* scan = ptr;
    size_t str_bytes = 0;
    for (uint32_t i = 0; i < V; i++) {
        if (scan + 6 > end) return false;
        uint8_t len = scan[5];
        scan += 6 + len;
        if (scan > end) return false;
        str_bytes += (size_t)len + 1;
    }
    m->vocab_strings = (char*)oso_alloc(str_bytes);
    if (!m->vocab_strings) return false;

    char* str_dst = m->vocab_strings;
    for (uint32_t i = 0; i < V; i++) {
        float score;
        memcpy(&score, ptr, 4);
        uint8_t type = ptr[4];
        uint8_t len  = ptr[5];
        ptr += 6;

        m->vocab[i].score = score;
        m->vocab[i].type  = type;
        m->vocab[i].len   = len;
        m->vocab[i].text  = str_dst;
        memcpy(str_dst, ptr, len);
        str_dst[len] = '\0';
        str_dst += len + 1;
        ptr += len;

        // Detect <0xXX> byte fallback tokens (type == 6)
        if (type == 6 && len == 6 && m->vocab[i].text[0] == '<' &&
            m->vocab[i].text[1] == '0' && m->vocab[i].text[2] == 'x' &&
            m->vocab[i].text[5] == '>') {
            unsigned int bval = 0;
            if (sscanf(m->vocab[i].text + 3, "%2x", &bval) == 1 && bval < 256) {
                m->byte_tokens[bval] = (int)i;
            }
        }
    }

    // 2. Map weight pointers (copy F32 norms into an aligned buffer for Xtensa)
    size_t norm_total_floats = (size_t)(2 * L + 1) * D;
    m->norm_weights_buf = (float*)oso_alloc(norm_total_floats * sizeof(float));
    if (!m->norm_weights_buf) return false;
    size_t norm_cursor = 0;

    auto take_q4 = [&](size_t elems) -> OsoBlockQ4_0* {
        size_t nb = (elems / 32) * sizeof(OsoBlockQ4_0);
        if (ptr + nb > end) return nullptr;
        OsoBlockQ4_0* p = (OsoBlockQ4_0*)ptr;
        ptr += nb;
        return p;
    };
    auto take_f32 = [&](size_t elems) -> float* {
        size_t nb = elems * sizeof(float);
        if (ptr + nb > end) return nullptr;
        float* dst = m->norm_weights_buf + norm_cursor;
        memcpy(dst, ptr, nb);
        norm_cursor += elems;
        ptr += nb;
        return dst;
    };

    m->token_embd    = take_q4((size_t)V * D);
    m->output_norm   = take_f32(D);
    m->output_weight = take_q4((size_t)V * D);
    if (!m->token_embd || !m->output_norm || !m->output_weight) return false;

    m->layers = (OsoLayerWeights*)oso_alloc(L * sizeof(OsoLayerWeights));
    if (!m->layers) return false;

    for (uint32_t l = 0; l < L; l++) {
        OsoLayerWeights* lw = &m->layers[l];
        lw->attn_norm = take_f32(D);
        lw->wq        = take_q4((size_t)D * D);
        lw->wk        = take_q4((size_t)kv_dim * D);
        lw->wv        = take_q4((size_t)kv_dim * D);
        lw->wo        = take_q4((size_t)D * D);
        lw->ffn_norm  = take_f32(D);
        lw->w_gate    = take_q4((size_t)H * D);
        lw->w_up      = take_q4((size_t)H * D);
        lw->w_down    = take_q4((size_t)D * H);
        if (!lw->attn_norm || !lw->wq || !lw->wk || !lw->wv || !lw->wo ||
            !lw->ffn_norm || !lw->w_gate || !lw->w_up || !lw->w_down) {
            return false;
        }
    }

    // 3. Allocate runtime scratch buffers & KV cache in PSRAM
    uint32_t max_in = (D > H) ? D : H;
    m->x           = (float*)oso_alloc(D * sizeof(float));
    m->xb          = (float*)oso_alloc(D * sizeof(float));
    m->xb2         = (float*)oso_alloc(D * sizeof(float));
    m->hb          = (float*)oso_alloc(H * sizeof(float));
    m->hb2         = (float*)oso_alloc(H * sizeof(float));
    m->q           = (float*)oso_alloc(D * sizeof(float));
    m->k           = (float*)oso_alloc(kv_dim * sizeof(float));
    m->v           = (float*)oso_alloc(kv_dim * sizeof(float));
    m->att         = (float*)oso_alloc(m->cfg.n_heads * S * sizeof(float));
    m->logits      = (float*)oso_alloc(V * sizeof(float));
    m->qx          = (OsoBlockQ8_0*)oso_alloc((max_in / 32) * sizeof(OsoBlockQ8_0));
    m->key_cache   = (float*)oso_alloc((size_t)L * S * kv_dim * sizeof(float));
    m->value_cache = (float*)oso_alloc((size_t)L * S * kv_dim * sizeof(float));

    uint32_t head_dim = D / m->cfg.n_heads;
    m->rope_cos    = (float*)oso_alloc((size_t)S * (head_dim / 2) * sizeof(float));
    m->rope_sin    = (float*)oso_alloc((size_t)S * (head_dim / 2) * sizeof(float));

    if (!m->x || !m->xb || !m->xb2 || !m->hb || !m->hb2 || !m->q || !m->k ||
        !m->v || !m->att || !m->logits || !m->qx || !m->key_cache || !m->value_cache ||
        !m->rope_cos || !m->rope_sin) {
        return false;
    }

    // Precompute RoPE cos/sin table
    for (uint32_t pos = 0; pos < S; pos++) {
        for (uint32_t i = 0; i < head_dim / 2; i++) {
            float freq = 1.0f / powf(m->cfg.rope_freq_base, (float)(2 * i) / (float)head_dim);
            float val  = (float)pos * freq;
            m->rope_cos[pos * (head_dim / 2) + i] = cosf(val);
            m->rope_sin[pos * (head_dim / 2) + i] = sinf(val);
        }
    }

    return true;
}

void oso_destroy(OsoModel* m) {
    if (!m) return;
    oso_free(m->vocab);
    oso_free(m->vocab_strings);
    oso_free(m->norm_weights_buf);
    oso_free(m->layers);
    oso_free(m->x);
    oso_free(m->xb);
    oso_free(m->xb2);
    oso_free(m->hb);
    oso_free(m->hb2);
    oso_free(m->q);
    oso_free(m->k);
    oso_free(m->v);
    oso_free(m->att);
    oso_free(m->logits);
    oso_free(m->qx);
    oso_free(m->key_cache);
    oso_free(m->value_cache);
    oso_free(m->rope_cos);
    oso_free(m->rope_sin);
    oso_free(m->raw_blob);
    memset(m, 0, sizeof(OsoModel));
}

// ---------------------------------------------------------------------------
// Transformer Forward Pass
// ---------------------------------------------------------------------------
float* oso_forward(OsoModel* m, int token, int pos) {
    const uint32_t D = m->cfg.dim;
    const uint32_t H = m->cfg.hidden_dim;
    const uint32_t L = m->cfg.n_layers;
    const uint32_t S = m->cfg.seq_len;
    const uint32_t n_heads = m->cfg.n_heads;
    const uint32_t n_kv_heads = m->cfg.n_kv_heads;
    const uint32_t head_dim = D / n_heads;
    const uint32_t kv_dim = head_dim * n_kv_heads;
    const uint32_t kv_mul = n_heads / n_kv_heads;
    const float eps = m->cfg.rms_norm_eps;

    if (token < 0 || (uint32_t)token >= m->cfg.vocab_size) token = 0;
    if (pos < 0) pos = 0;
    if ((uint32_t)pos >= S) pos = (int)(S - 1);

    // 1. Token embedding lookup (Q4_0 -> float)
    const OsoBlockQ4_0* emb_row = m->token_embd + (size_t)token * (D / 32);
    dequantize_row_q4_0(emb_row, m->x, (int)D);

    const float* cos_row = m->rope_cos + (size_t)pos * (head_dim / 2);
    const float* sin_row = m->rope_sin + (size_t)pos * (head_dim / 2);

    // 2. Transformer layers
    for (uint32_t l = 0; l < L; l++) {
        const OsoLayerWeights* lw = &m->layers[l];

        // Attention RMSNorm
        rmsnorm(m->xb, m->x, lw->attn_norm, (int)D, eps);

        // Q, K, V projections
        matmul_q4_q8(m->q, lw->wq, m->xb, m->qx, (int)D, (int)D);
        matmul_q4_q8(m->k, lw->wk, m->xb, m->qx, (int)D, (int)kv_dim);
        matmul_q4_q8(m->v, lw->wv, m->xb, m->qx, (int)D, (int)kv_dim);

        // RoPE (Llama normal interleaved pairs: (2*i, 2*i + 1))
        for (uint32_t h = 0; h < n_heads; h++) {
            float* qh = m->q + h * head_dim;
            for (uint32_t i = 0; i < head_dim / 2; i++) {
                float fcr = cos_row[i];
                float fci = sin_row[i];
                float q0 = qh[2 * i];
                float q1 = qh[2 * i + 1];
                qh[2 * i]     = q0 * fcr - q1 * fci;
                qh[2 * i + 1] = q0 * fci + q1 * fcr;
            }
        }
        for (uint32_t h = 0; h < n_kv_heads; h++) {
            float* kh = m->k + h * head_dim;
            for (uint32_t i = 0; i < head_dim / 2; i++) {
                float fcr = cos_row[i];
                float fci = sin_row[i];
                float k0 = kh[2 * i];
                float k1 = kh[2 * i + 1];
                kh[2 * i]     = k0 * fcr - k1 * fci;
                kh[2 * i + 1] = k0 * fci + k1 * fcr;
            }
        }

        // Store K, V in KV cache
        size_t loff = (size_t)l * S * kv_dim;
        memcpy(m->key_cache + loff + (size_t)pos * kv_dim, m->k, kv_dim * sizeof(float));
        memcpy(m->value_cache + loff + (size_t)pos * kv_dim, m->v, kv_dim * sizeof(float));

        // Multi-head attention
        float inv_sqrt_hd = 1.0f / sqrtf((float)head_dim);
        for (uint32_t h = 0; h < n_heads; h++) {
            const float* qh = m->q + h * head_dim;
            float* atth = m->att + h * S;
            uint32_t kv_h = h / kv_mul;

            for (int t = 0; t <= pos; t++) {
                const float* kh = m->key_cache + loff + (size_t)t * kv_dim + kv_h * head_dim;
                float score = 0.0f;
                for (uint32_t i = 0; i < head_dim; i++) {
                    score += qh[i] * kh[i];
                }
                atth[t] = score * inv_sqrt_hd;
            }

            softmax(atth, pos + 1);

            float* xbh = m->xb + h * head_dim;
            memset(xbh, 0, head_dim * sizeof(float));
            for (int t = 0; t <= pos; t++) {
                const float* vh = m->value_cache + loff + (size_t)t * kv_dim + kv_h * head_dim;
                float a = atth[t];
                for (uint32_t i = 0; i < head_dim; i++) {
                    xbh[i] += a * vh[i];
                }
            }
        }

        // Output projection + residual
        matmul_q4_q8(m->xb2, lw->wo, m->xb, m->qx, (int)D, (int)D);
        for (uint32_t i = 0; i < D; i++) {
            m->x[i] += m->xb2[i];
        }

        // FFN RMSNorm
        rmsnorm(m->xb, m->x, lw->ffn_norm, (int)D, eps);

        // SwiGLU: silu(w_gate * xb) * (w_up * xb)
        matmul_q4_q8(m->hb,  lw->w_gate, m->xb, m->qx, (int)D, (int)H);
        matmul_q4_q8(m->hb2, lw->w_up,   m->xb, m->qx, (int)D, (int)H);
        for (uint32_t i = 0; i < H; i++) {
            float val = m->hb[i];
            val *= 1.0f / (1.0f + expf(-val));
            m->hb[i] = val * m->hb2[i];
        }

        // FFN down + residual
        matmul_q4_q8(m->xb, lw->w_down, m->hb, m->qx, (int)H, (int)D);
        for (uint32_t i = 0; i < D; i++) {
            m->x[i] += m->xb[i];
        }
    }

    // 3. Final RMSNorm & LM head logits
    rmsnorm(m->x, m->x, m->output_norm, (int)D, eps);
    matmul_q4_q8(m->logits, m->output_weight, m->x, m->qx, (int)D, (int)m->cfg.vocab_size);

    return m->logits;
}

// ---------------------------------------------------------------------------
// SentencePiece BPE Tokenizer
// ---------------------------------------------------------------------------
static int vocab_lookup(const OsoModel* m, const char* str, size_t len) {
    for (uint32_t i = 0; i < m->cfg.vocab_size; i++) {
        if (m->vocab[i].len == len && memcmp(m->vocab[i].text, str, len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int oso_encode_segment(const OsoModel* m, const char* text, size_t in_len,
                              int* out_tokens, int max_tokens) {
    if (in_len == 0 || max_tokens <= 0) return 0;

    // Preprocess: prepend ▁ if add_space_prefix, and replace ' ' with ▁ (\xE2\x96\x81)
    size_t buf_cap = in_len * 3 + 8;
    char* norm = (char*)malloc(buf_cap);
    if (!norm) return 0;

    size_t p = 0;
    bool add_prefix = (m->cfg.flags & 1u) != 0;
    if (add_prefix && text[0] != ' ' && text[0] != '\n') {
        norm[p++] = '\xE2';
        norm[p++] = '\x96';
        norm[p++] = '\x81';
    }
    for (size_t i = 0; i < in_len; i++) {
        if (text[i] == ' ') {
            norm[p++] = '\xE2';
            norm[p++] = '\x96';
            norm[p++] = '\x81';
        } else {
            norm[p++] = text[i];
        }
    }
    norm[p] = '\0';

    // Split into initial UTF-8 codepoint tokens (or byte fallback)
    int* work = (int*)malloc((p + 4) * sizeof(int));
    if (!work) { free(norm); return 0; }
    int nw = 0;

    size_t idx = 0;
    while (idx < p && nw < (int)p + 2) {
        uint8_t c = (uint8_t)norm[idx];
        size_t clen = 1;
        if ((c & 0xE0) == 0xC0) clen = 2;
        else if ((c & 0xF0) == 0xE0) clen = 3;
        else if ((c & 0xF8) == 0xF0) clen = 4;
        if (idx + clen > p) clen = 1;

        int id = vocab_lookup(m, norm + idx, clen);
        if (id >= 0) {
            work[nw++] = id;
        } else {
            for (size_t b = 0; b < clen; b++) {
                uint8_t bv = (uint8_t)norm[idx + b];
                int bid = m->byte_tokens[bv];
                work[nw++] = (bid >= 0) ? bid : 0;
            }
        }
        idx += clen;
    }
    free(norm);

    // BPE merge loop: find adjacent pair with highest SentencePiece score
    char merge_buf[512];
    while (nw >= 2) {
        float best_score = -1e30f;
        int best_id = -1;
        int best_pos = -1;

        for (int i = 0; i < nw - 1; i++) {
            const OsoToken* t1 = &m->vocab[work[i]];
            const OsoToken* t2 = &m->vocab[work[i + 1]];
            if (t1->type == 3 || t2->type == 3 || t1->type == 4 || t2->type == 4) continue;
            size_t mlen = (size_t)t1->len + (size_t)t2->len;
            if (mlen >= sizeof(merge_buf)) continue;
            memcpy(merge_buf, t1->text, t1->len);
            memcpy(merge_buf + t1->len, t2->text, t2->len);
            int mid = vocab_lookup(m, merge_buf, mlen);
            if (mid >= 0 && m->vocab[mid].score > best_score) {
                best_score = m->vocab[mid].score;
                best_id = mid;
                best_pos = i;
            }
        }

        if (best_pos < 0) break;
        work[best_pos] = best_id;
        for (int i = best_pos + 1; i < nw - 1; i++) {
            work[i] = work[i + 1];
        }
        nw--;
    }

    int n = 0;
    for (int i = 0; i < nw && n < max_tokens; i++) {
        out_tokens[n++] = work[i];
    }
    free(work);
    return n;
}

int oso_encode(const OsoModel* m, const char* text, int add_bos, int* out_tokens, int max_tokens) {
    if (!m || !text || !out_tokens || max_tokens <= 0) return 0;

    int n = 0;
    if (add_bos) {
        out_tokens[n++] = (int)m->cfg.bos_id;
    }
    if (text[0] == '\0') return n;

    size_t in_len = strlen(text);
    size_t seg_start = 0;
    size_t i = 0;
    while (i < in_len && n < max_tokens) {
        // Check for user-defined special tokens (type == 4, e.g. "Tú:", "Lyrion:")
        int best_sp = -1;
        size_t best_sp_len = 0;
        for (uint32_t tid = 0; tid < m->cfg.vocab_size; tid++) {
            if (m->vocab[tid].type != 4 || m->vocab[tid].len == 0) continue;
            size_t tlen = m->vocab[tid].len;
            if (i + tlen <= in_len && tlen > best_sp_len &&
                memcmp(text + i, m->vocab[tid].text, tlen) == 0) {
                best_sp = (int)tid;
                best_sp_len = tlen;
            }
        }
        if (best_sp >= 0) {
            if (i > seg_start) {
                n += oso_encode_segment(m, text + seg_start, i - seg_start,
                                        out_tokens + n, max_tokens - n);
            }
            if (n < max_tokens) out_tokens[n++] = best_sp;
            i += best_sp_len;
            seg_start = i;
        } else {
            i++;
        }
    }
    if (seg_start < in_len && n < max_tokens) {
        n += oso_encode_segment(m, text + seg_start, in_len - seg_start,
                                out_tokens + n, max_tokens - n);
    }
    return n;
}

int oso_decode_token(const OsoModel* m, int token_id, char* out_buf, int buf_size) {
    if (!m || token_id < 0 || (uint32_t)token_id >= m->cfg.vocab_size || buf_size <= 0) {
        if (buf_size > 0) out_buf[0] = '\0';
        return 0;
    }
    const OsoToken* tok = &m->vocab[token_id];

    // Control tokens (<unk>, <s>, </s>, etc.)
    if (tok->type == 3) {
        out_buf[0] = '\0';
        return 0;
    }

    // Byte fallback token <0xXX>
    if (tok->type == 6 && tok->len == 6 && tok->text[0] == '<' &&
        tok->text[1] == '0' && tok->text[2] == 'x' && tok->text[5] == '>') {
        unsigned int bval = 0;
        if (sscanf(tok->text + 3, "%2x", &bval) == 1 && buf_size >= 2) {
            out_buf[0] = (char)(uint8_t)bval;
            out_buf[1] = '\0';
            return 1;
        }
    }

    // Normal token: replace ▁ (\xE2\x96\x81) with ' '
    int out_i = 0;
    int i = 0;
    while (i < tok->len && out_i < buf_size - 1) {
        if (i + 2 < tok->len &&
            (uint8_t)tok->text[i] == 0xE2 &&
            (uint8_t)tok->text[i + 1] == 0x96 &&
            (uint8_t)tok->text[i + 2] == 0x81) {
            out_buf[out_i++] = ' ';
            i += 3;
        } else {
            out_buf[out_i++] = tok->text[i++];
        }
    }
    out_buf[out_i] = '\0';
    return out_i;
}

// ---------------------------------------------------------------------------
// Sampling (repeat penalty + temperature + top-p)
// ---------------------------------------------------------------------------
static float oso_rand_f32(OsoModel* m) {
    m->rng_state ^= m->rng_state >> 12;
    m->rng_state ^= m->rng_state << 25;
    m->rng_state ^= m->rng_state >> 27;
    uint32_t r = (uint32_t)((m->rng_state * 0x2545F4914F6CDD1DULL) >> 32);
    return (float)(r >> 8) / 16777216.0f;
}

typedef struct {
    float prob;
    int   index;
} ProbIndex;

static int cmp_prob_desc(const void* a, const void* b) {
    const ProbIndex* pa = (const ProbIndex*)a;
    const ProbIndex* pb = (const ProbIndex*)b;
    if (pa->prob > pb->prob) return -1;
    if (pa->prob < pb->prob) return 1;
    return 0;
}

int oso_sample(OsoModel* m, float* logits, const int* history, int history_len,
               float temperature, float top_p, float repeat_penalty) {
    const int V = (int)m->cfg.vocab_size;

    // 1. Apply repeat penalty ONCE per unique token in recent history (standard llama.cpp style)
    if (repeat_penalty > 1.0f && history && history_len > 0) {
        const int window = 64;
        const int start = (history_len > window) ? (history_len - window) : 0;
        for (int i = start; i < history_len; i++) {
            int tid = history[i];
            if (tid < 0 || tid >= V) continue;
            bool seen = false;
            for (int j = start; j < i; j++) {
                if (history[j] == tid) { seen = true; break; }
            }
            if (seen) continue;
            if (logits[tid] > 0.0f) logits[tid] /= repeat_penalty;
            else logits[tid] *= repeat_penalty;
        }
    }

    // 2. Greedy if temperature <= 0
    if (temperature <= 1e-5f) {
        int best = 0;
        float best_v = logits[0];
        for (int i = 1; i < V; i++) {
            if (logits[i] > best_v) {
                best_v = logits[i];
                best = i;
            }
        }
        return best;
    }

    // 3. Temperature scaling + softmax
    float inv_temp = 1.0f / temperature;
    for (int i = 0; i < V; i++) {
        logits[i] *= inv_temp;
    }
    softmax(logits, V);

    // 4. Top-p (nucleus) filtering
    ProbIndex* pi = (ProbIndex*)malloc((size_t)V * sizeof(ProbIndex));
    if (!pi) {
        int best = 0;
        for (int i = 1; i < V; i++) if (logits[i] > logits[best]) best = i;
        return best;
    }

    const float cutoff = (1.0f - top_p) / (float)(V - 1);
    int n0 = 0;
    for (int i = 0; i < V; i++) {
        if (logits[i] >= cutoff) {
            pi[n0].index = i;
            pi[n0].prob  = logits[i];
            n0++;
        }
    }
    if (n0 == 0) {
        pi[0].index = 0;
        pi[0].prob = 1.0f;
        n0 = 1;
    }

    qsort(pi, (size_t)n0, sizeof(ProbIndex), cmp_prob_desc);

    float cum = 0.0f;
    int last_idx = n0 - 1;
    for (int i = 0; i < n0; i++) {
        cum += pi[i].prob;
        if (cum >= top_p) {
            last_idx = i;
            break;
        }
    }

    float r = oso_rand_f32(m) * cum;
    float cdf = 0.0f;
    int chosen = pi[last_idx].index;
    for (int i = 0; i <= last_idx; i++) {
        cdf += pi[i].prob;
        if (r < cdf) {
            chosen = pi[i].index;
            break;
        }
    }
    free(pi);
    return chosen;
}

// ---------------------------------------------------------------------------
// High-level streaming generation with stop-string detection
// ---------------------------------------------------------------------------
int oso_generate(OsoModel* m, const char* prompt, const OsoGenParams* params,
                 OsoTokenCallback cb, void* user_data, int* out_tokens_generated) {
    if (!m || !prompt || !params) return -1;

    const int S = (int)m->cfg.seq_len;
    int* tokens = (int*)malloc((size_t)S * sizeof(int));
    if (!tokens) return -1;

    int n_prompt = oso_encode(m, prompt, 1, tokens, S - 1);
    if (n_prompt <= 0) {
        free(tokens);
        return -1;
    }

    int pos = 0;
    int token = tokens[0];
    int n_gen = 0;
    int max_gen = params->max_tokens;
    if (n_prompt + max_gen > S) max_gen = S - n_prompt;

    const char* s1 = params->stop_str1 ? params->stop_str1 : "";
    const char* s2 = params->stop_str2 ? params->stop_str2 : "";
    size_t s1_len = strlen(s1);
    size_t s2_len = strlen(s2);

    // Small holdback buffer so stop strings like "Tú:" or "\n" are never printed
    char pending[64];
    size_t pending_len = 0;
    pending[0] = '\0';

    bool first_piece = true;
    char piece[128];

    while (pos < n_prompt + max_gen) {
        float* logits = oso_forward(m, token, pos);
        pos++;

        int next;
        if (pos < n_prompt) {
            next = tokens[pos];
        } else {
            next = oso_sample(m, logits, tokens, pos,
                              params->temperature, params->top_p, params->repeat_penalty);
            if (pos < S) tokens[pos] = next;
            n_gen++;

            if (next == (int)m->cfg.eos_id || next == (int)m->cfg.bos_id) {
                break;
            }

            int plen = oso_decode_token(m, next, piece, sizeof(piece));
            if (plen > 0) {
                const char* emit_src = piece;
                size_t emit_len = (size_t)plen;
                // Trim single leading space on very first generated token after "Lyrion:" / "Oso:"
                if (first_piece && emit_src[0] == ' ') {
                    emit_src++;
                    emit_len--;
                }
                first_piece = false;

                if (emit_len > 0 && pending_len + emit_len < sizeof(pending) - 1) {
                    memcpy(pending + pending_len, emit_src, emit_len);
                    pending_len += emit_len;
                    pending[pending_len] = '\0';

                    // Check for stop_str2 (e.g. "\n")
                    if (s2_len > 0) {
                        char* hit2 = strstr(pending, s2);
                        if (hit2) {
                            *hit2 = '\0';
                            if (pending[0] != '\0' && cb) cb(pending, next, user_data);
                            pending_len = 0;
                            break;
                        }
                    }
                    // Check for stop_str1 (e.g. "Tú:")
                    if (s1_len > 0) {
                        char* hit1 = strstr(pending, s1);
                        if (hit1) {
                            *hit1 = '\0';
                            if (pending[0] != '\0' && cb) cb(pending, next, user_data);
                            pending_len = 0;
                            break;
                        }
                    }

                    // Flush safe prefix that cannot be a partial match of s1 or s2
                    size_t hold = 0;
                    for (size_t k = 1; k < s1_len && k <= pending_len; k++) {
                        if (memcmp(pending + pending_len - k, s1, k) == 0) {
                            if (k > hold) hold = k;
                        }
                    }
                    for (size_t k = 1; k < s2_len && k <= pending_len; k++) {
                        if (memcmp(pending + pending_len - k, s2, k) == 0) {
                            if (k > hold) hold = k;
                        }
                    }

                    size_t flush_len = pending_len - hold;
                    if (flush_len > 0) {
                        char saved = pending[flush_len];
                        pending[flush_len] = '\0';
                        if (cb && !cb(pending, next, user_data)) {
                            pending_len = 0;
                            break;
                        }
                        pending[flush_len] = saved;
                        memmove(pending, pending + flush_len, hold);
                        pending_len = hold;
                        pending[pending_len] = '\0';
                    }
                }
            }
        }

        token = next;

#ifdef ARDUINO
        // Feed FreeRTOS watchdog during long generations
        if ((pos & 3) == 0) {
            vTaskDelay(1);
        }
#endif
    }

    if (pending_len > 0 && cb) {
        cb(pending, -1, user_data);
    }

    if (out_tokens_generated) *out_tokens_generated = n_gen;
    free(tokens);
    return 0;
}
