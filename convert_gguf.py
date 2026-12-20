#!/usr/bin/env python3
"""Convert oso_es_general_q4 GGUF (Q4_0/F32) into flat OSOB binary for ESP32-S3."""

import os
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


def tensor_nbytes(dims, ggml_type):
    n = 1
    for d in dims:
        n *= d
    if ggml_type == 0:  # F32
        return n * 4
    elif ggml_type == 2:  # Q4_0
        assert n % 32 == 0
        return (n // 32) * 18
    raise ValueError(f"Unsupported ggml_type {ggml_type}")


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

        def read_tensor_bytes(name, expected_type):
            dims, gtype, offset = tensors[name]
            assert gtype == expected_type, f"{name}: got type {gtype}, expected {expected_type}"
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

        # Build body first so we know total_size
        body = bytearray()

        # 1. Tokenizer
        for i in range(vocab_size):
            tb = tokens[i].encode("utf-8")
            assert len(tb) < 256
            body += struct.pack("<fBB", float(scores[i]), int(ttypes[i]), len(tb))
            body += tb

        # 2. Weights
        body += read_tensor_bytes("token_embd.weight", 2)  # Q4_0
        body += read_tensor_bytes("output_norm.weight", 0)  # F32
        body += read_tensor_bytes("output.weight", 2)       # Q4_0

        for l in range(n_layers):
            body += read_tensor_bytes(f"blk.{l}.attn_norm.weight", 0)
            body += read_tensor_bytes(f"blk.{l}.attn_q.weight", 2)
            body += read_tensor_bytes(f"blk.{l}.attn_k.weight", 2)
            body += read_tensor_bytes(f"blk.{l}.attn_v.weight", 2)
            body += read_tensor_bytes(f"blk.{l}.attn_output.weight", 2)
            body += read_tensor_bytes(f"blk.{l}.ffn_norm.weight", 0)
            body += read_tensor_bytes(f"blk.{l}.ffn_gate.weight", 2)
            body += read_tensor_bytes(f"blk.{l}.ffn_up.weight", 2)
            body += read_tensor_bytes(f"blk.{l}.ffn_down.weight", 2)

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

        print(f"Converted {src_path} -> {dst_path}")
        print(f"Total size: {total_size} bytes ({total_size / (1024*1024):.2f} MiB)")
        print(f"Config: vocab={vocab_size}, dim={dim}, hidden={hidden_dim}, layers={n_layers}, heads={n_heads}/{n_kv_heads}, seq={seq_len}")


if __name__ == "__main__":
    src = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("oso_es_general_q4 (1).gguf")
    dst = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("Oso_ESP32S3_Serial/model_data/oso_es_q4.bin")
    convert(src, dst)
