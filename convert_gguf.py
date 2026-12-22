#!/usr/bin/env python3
"""Convert Llama GGUF (Q4_0 or F16 + F32 norms) into flat OSOB binary for ESP32-S3.

Zero external dependencies (pure Python 3).
Supports:
  - Q4_0 tensors (copied directly, e.g. lyrion_osob_7m_q4_0.gguf)
  - F16 tensors (quantized to Q4_0 on the fly, e.g. lyrion_x_final_f16.gguf)
  - Tied embeddings (if output.weight is absent, reuses token_embd.weight)
"""

import struct
import sys
from pathlib import Path

MAGIC = 0x424F534F  # "OSOB"
VERSION = 1


def read_string(f):
    length = struct.unpack("<Q", f.read(8))[0]
    return f.read(length).decode("utf-8", errors="replace")


def read_value(f, vtype):
    if vtype == 0:
        return struct.unpack("<B", f.read(1))[0]
    elif vtype == 1:
        return struct.unpack("<b", f.read(1))[0]
    elif vtype == 2:
        return struct.unpack("<H", f.read(2))[0]
    elif vtype == 3:
        return struct.unpack("<h", f.read(2))[0]
    elif vtype == 4:
        return struct.unpack("<I", f.read(4))[0]
    elif vtype == 5:
        return struct.unpack("<i", f.read(4))[0]
    elif vtype == 6:
        return struct.unpack("<f", f.read(4))[0]
    elif vtype == 7:
        return struct.unpack("<B", f.read(1))[0] != 0
    elif vtype == 8:
        return read_string(f)
    elif vtype == 9:
        elem_type, count = struct.unpack("<IQ", f.read(12))
        return [read_value(f, elem_type) for _ in range(count)]
    elif vtype == 10:
        return struct.unpack("<Q", f.read(8))[0]
    elif vtype == 11:
        return struct.unpack("<q", f.read(8))[0]
    elif vtype == 12:
        return struct.unpack("<d", f.read(8))[0]
    raise ValueError(f"Unsupported GGUF type {vtype}")


def tensor_elem_count(dims):
    n = 1
    for d in dims:
        n *= d
    return n


def tensor_nbytes(dims, ggml_type):
    n = tensor_elem_count(dims)
    if ggml_type == 0:  # F32
        return n * 4
    elif ggml_type == 1:  # F16
        return n * 2
    elif ggml_type == 2:  # Q4_0
        assert n % 32 == 0
        return (n // 32) * 18
    raise ValueError(f"Unsupported ggml_type {ggml_type}")


def quantize_f16_to_q4_0(raw_f16: bytes) -> bytes:
    """Convert raw little-endian IEEE 754 float16 tensor bytes to ggml Q4_0 blocks."""
    n = len(raw_f16) // 2
    assert n % 32 == 0, f"Tensor size {n} not divisible by 32"
    floats = struct.unpack(f"<{n}e", raw_f16)
    out = bytearray((n // 32) * 18)
    op = 0
    for i in range(0, n, 32):
        blk = floats[i : i + 32]
        amax = 0.0
        max_v = 0.0
        for v in blk:
            av = abs(v)
            if av > amax:
                amax = av
                max_v = v
        # Standard ggml Q4_0 scale: d = max / -8
        d = max_v / -8.0
        inv_d = (1.0 / d) if d != 0.0 else 0.0
        # Store scale as f16
        try:
            struct.pack_into("<e", out, op, d)
        except OverflowError:
            struct.pack_into("<e", out, op, 0.0)
        op += 2
        # Pack nibbles: low nibble = idx 0..15, high nibble = idx 16..31
        for j in range(16):
            q0 = int(blk[j] * inv_d + 8.5)
            if q0 < 0:
                q0 = 0
            elif q0 > 15:
                q0 = 15
            q1 = int(blk[j + 16] * inv_d + 8.5)
            if q1 < 0:
                q1 = 0
            elif q1 > 15:
                q1 = 15
            out[op + j] = q0 | (q1 << 4)
        op += 16
    return bytes(out)


def convert(src_path: Path, dst_path: Path):
    with open(src_path, "rb") as f:
        assert f.read(4) == b"GGUF"
        version, tensor_count, kv_count = struct.unpack("<IQQ", f.read(20))
        meta = {}
        for _ in range(kv_count):
            k = read_string(f)
            vt = struct.unpack("<I", f.read(4))[0]
            meta[k] = read_value(f, vt)

        tensors = {}
        for _ in range(tensor_count):
            name = read_string(f)
            ndims = struct.unpack("<I", f.read(4))[0]
            dims = struct.unpack(f"<{ndims}Q", f.read(8 * ndims))
            gtype, offset = struct.unpack("<IQ", f.read(12))
            tensors[name] = (dims, gtype, offset)

        align = meta.get("general.alignment", 32)
        pos = f.tell()
        data_start = ((pos + align - 1) // align) * align

        def read_q4_bytes(name):
            dims, gtype, offset = tensors[name]
            nbytes = tensor_nbytes(dims, gtype)
            f.seek(data_start + offset)
            raw = f.read(nbytes)
            assert len(raw) == nbytes
            if gtype == 2:  # already Q4_0
                return raw
            elif gtype == 1:  # F16 -> Q4_0
                return quantize_f16_to_q4_0(raw)
            else:
                raise ValueError(f"{name}: unsupported weight type {gtype} (expected Q4_0 or F16)")

        def read_f32_bytes(name):
            dims, gtype, offset = tensors[name]
            assert gtype == 0, f"{name}: got type {gtype}, expected F32 (0)"
            nbytes = tensor_nbytes(dims, gtype)
            f.seek(data_start + offset)
            raw = f.read(nbytes)
            assert len(raw) == nbytes
            return raw

        tokens = meta["tokenizer.ggml.tokens"]
        scores = meta["tokenizer.ggml.scores"]
        ttypes = meta["tokenizer.ggml.token_type"]

        vocab_size = len(tokens)
        dim = meta["llama.embedding_length"]
        hidden_dim = meta["llama.feed_forward_length"]
        n_layers = meta["llama.block_count"]
        n_heads = meta["llama.attention.head_count"]
        n_kv_heads = meta["llama.attention.head_count_kv"]
        seq_len = meta["llama.context_length"]
        bos_id = meta["tokenizer.ggml.bos_token_id"]
        eos_id = meta["tokenizer.ggml.eos_token_id"]
        rms_eps = meta["llama.attention.layer_norm_rms_epsilon"]
        rope_base = meta["llama.rope.freq_base"]
        add_space_prefix = 1 if meta.get("tokenizer.ggml.add_space_prefix", True) else 0

        body = bytearray()

        # 1. Tokenizer
        for i in range(vocab_size):
            tb = tokens[i].encode("utf-8")
            assert len(tb) < 256
            body += struct.pack("<fBB", float(scores[i]), int(ttypes[i]), len(tb))
            body += tb

        # 2. Weights
        print("Converting embeddings...")
        tok_embd = read_q4_bytes("token_embd.weight")
        body += tok_embd
        body += read_f32_bytes("output_norm.weight")
        if "output.weight" in tensors:
            body += read_q4_bytes("output.weight")
        else:
            print("  (output.weight not found -> tying to token_embd.weight)")
            body += tok_embd

        for l in range(n_layers):
            print(f"Converting layer {l + 1}/{n_layers}...")
            body += read_f32_bytes(f"blk.{l}.attn_norm.weight")
            body += read_q4_bytes(f"blk.{l}.attn_q.weight")
            body += read_q4_bytes(f"blk.{l}.attn_k.weight")
            body += read_q4_bytes(f"blk.{l}.attn_v.weight")
            body += read_q4_bytes(f"blk.{l}.attn_output.weight")
            body += read_f32_bytes(f"blk.{l}.ffn_norm.weight")
            body += read_q4_bytes(f"blk.{l}.ffn_gate.weight")
            body += read_q4_bytes(f"blk.{l}.ffn_up.weight")
            body += read_q4_bytes(f"blk.{l}.ffn_down.weight")

        total_size = 64 + len(body)
        header = struct.pack(
            "<12I2f2I",
            MAGIC,
            VERSION,
            vocab_size,
            dim,
            hidden_dim,
            n_layers,
            n_heads,
            n_kv_heads,
            seq_len,
            bos_id,
            eos_id,
            32,  # q4_block_size
            rms_eps,
            rope_base,
            add_space_prefix,
            total_size,
        )
        assert len(header) == 64

        dst_path.parent.mkdir(parents=True, exist_ok=True)
        with open(dst_path, "wb") as out:
            out.write(header)
            out.write(body)

        kv_dim = (dim * n_kv_heads) // n_heads
        kv_bytes = 2 * n_layers * seq_len * kv_dim * 4
        est_psram_mb = (total_size + kv_bytes + 128 * 1024) / (1024 * 1024)
        print(f"\nConverted {src_path} -> {dst_path}")
        print(f"File size:  {total_size:,} bytes ({total_size / (1024*1024):.2f} MiB)")
        print(f"KV cache:   {kv_bytes:,} bytes ({kv_bytes / (1024*1024):.2f} MiB, float32)")
        print(f"Est. PSRAM: {est_psram_mb:.2f} MiB / 8.00 MiB {'[FITS!]' if est_psram_mb < 7.8 else '[TOO BIG!]'}")
        print(f"Config: vocab={vocab_size}, dim={dim}, hidden={hidden_dim}, layers={n_layers}, heads={n_heads}/{n_kv_heads}, seq={seq_len}")


if __name__ == "__main__":
    src = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("lyrion_osob_7m_q4_0.gguf")
    dst = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("LyrionOSOB_ESP32S3_Serial/model_data/lyrion_osob_7m_q4.bin")
    convert(src, dst)
