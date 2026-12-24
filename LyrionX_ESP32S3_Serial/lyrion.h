#pragma once

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Must match convert_gguf.py header (64 bytes, little-endian)
#define OSO_MAGIC 0x424F534F  // "OSOB"
#define OSO_VERSION 1

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t version;
    uint32_t vocab_size;
    uint32_t dim;
    uint32_t hidden_dim;
    uint32_t n_layers;
    uint32_t n_heads;
    uint32_t n_kv_heads;
    uint32_t seq_len;
    uint32_t bos_id;
    uint32_t eos_id;
    uint32_t q4_block_size;
    float    rms_norm_eps;
    float    rope_freq_base;
    uint32_t flags;       // bit 0: add_space_prefix
    uint32_t total_size;
} OsoHeader;

typedef struct {
    float   score;
    uint8_t type;
    uint8_t len;
    char*   text;
} OsoToken;

// Q4_0 block: 2 bytes f16 scale + 16 bytes packed nibbles = 18 bytes for 32 weights
typedef struct __attribute__((packed)) {
    uint16_t d;
    uint8_t  qs[16];
} OsoBlockQ4_0;

// Q8_0 activation block: 4 bytes float scale + 32 int8 quantized values
typedef struct {
    float  d;
    int8_t qs[32];
} OsoBlockQ8_0;

typedef struct {
    float*       attn_norm;   // [dim]
    OsoBlockQ4_0* wq;         // [dim * dim / 32]
    OsoBlockQ4_0* wk;         // [kv_dim * dim / 32]
    OsoBlockQ4_0* wv;         // [kv_dim * dim / 32]
    OsoBlockQ4_0* wo;         // [dim * dim / 32]
    float*       ffn_norm;    // [dim]
    OsoBlockQ4_0* w_gate;     // [hidden_dim * dim / 32]
    OsoBlockQ4_0* w_up;       // [hidden_dim * dim / 32]
    OsoBlockQ4_0* w_down;     // [dim * hidden_dim / 32]
} OsoLayerWeights;

typedef struct {
    OsoHeader cfg;

    // Raw blob loaded into PSRAM (or RAM on PC)
    uint8_t* raw_blob;
    size_t   raw_blob_size;

    // Tokenizer
    OsoToken* vocab;
    char*     vocab_strings;
    int       byte_tokens[256];

    // Weight pointers (Q4_0 inside raw_blob; F32 norms copied to aligned buffer)
    OsoBlockQ4_0*    token_embd;
    float*           norm_weights_buf;
    float*           output_norm;
    OsoBlockQ4_0*    output_weight;
    OsoLayerWeights* layers;

    // Runtime state & KV cache (allocated in PSRAM)
    float*       x;
    float*       xb;
    float*       xb2;
    float*       hb;
    float*       hb2;
    float*       q;
    float*       k;
    float*       v;
    float*       att;
    float*       logits;
    OsoBlockQ8_0* qx;
    float*       key_cache;
    float*       value_cache;
    float*       rope_cos;
    float*       rope_sin;

    // RNG state
    uint64_t rng_state;
} OsoModel;

// Allocate using ps_malloc on ESP32, malloc on PC
void* oso_alloc(size_t bytes);
void  oso_free(void* ptr);

// Load model from raw buffer (takes ownership of raw_blob or copies? Takes ownership!)
bool oso_init_from_buffer(OsoModel* m, uint8_t* raw_blob, size_t blob_size);
void oso_destroy(OsoModel* m);

// Tokenizer
int  oso_encode(const OsoModel* m, const char* text, int add_bos, int* out_tokens, int max_tokens);
int  oso_decode_token(const OsoModel* m, int token_id, char* out_buf, int buf_size);

// Forward pass for one token at position `pos`
float* oso_forward(OsoModel* m, int token, int pos);

// Sampling
int oso_sample(OsoModel* m, float* logits, const int* history, int history_len,
               float temperature, float top_p, float repeat_penalty);

// Streaming generation callback: return false to stop early
typedef bool (*OsoTokenCallback)(const char* piece, int token_id, void* user_data);

typedef struct {
    int   max_tokens;
    float temperature;
    float top_p;
    float repeat_penalty;
    const char* stop_str1;  // e.g. "Tú:"
    const char* stop_str2;  // e.g. "\n"
} OsoGenParams;

int oso_generate(OsoModel* m, const char* prompt, const OsoGenParams* params,
                 OsoTokenCallback cb, void* user_data, int* out_tokens_generated);

#ifdef __cplusplus
}
#endif
