import struct
import sys
from pathlib import Path

GGUF_TYPES = {
    0: "UINT8",
    1: "INT8",
    2: "UINT16",
    3: "INT16",
    4: "UINT32",
    5: "INT32",
    6: "FLOAT32",
    7: "BOOL",
    8: "STRING",
    9: "ARRAY",
    10: "UINT64",
    11: "INT64",
    12: "FLOAT64",
}

GGML_TYPES = {
    0: "F32",
    1: "F16",
    2: "Q4_0",
    3: "Q4_1",
    6: "Q5_0",
    7: "Q5_1",
    8: "Q8_0",
    9: "Q8_1",
    10: "Q2_K",
    11: "Q3_K",
    12: "Q4_K",
    13: "Q5_K",
    14: "Q6_K",
    15: "Q8_K",
    16: "IQ2_XXS",
    17: "IQ2_XS",
    18: "IQ3_XXS",
    19: "IQ1_S",
    20: "IQ4_NL",
    21: "IQ3_S",
    22: "IQ2_S",
    23: "IQ4_XS",
    24: "I8",
    25: "I16",
    26: "I32",
    27: "I64",
    28: "F64",
    29: "IQ1_M",
    30: "BF16",
}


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
    else:
        raise ValueError(f"Unknown GGUF value type: {vtype}")


def inspect(path):
    with open(path, "rb") as f:
        magic = f.read(4)
        assert magic == b"GGUF", f"Bad magic: {magic}"
        version, tensor_count, kv_count = struct.unpack("<IQQ", f.read(20))
        print(f"File: {path} ({Path(path).stat().st_size} bytes)")
        print(f"GGUF version: {version}, tensors: {tensor_count}, kv_count: {kv_count}")
        print("\n--- METADATA ---")
        meta = {}
        for _ in range(kv_count):
            key = read_string(f)
            vtype = struct.unpack("<I", f.read(4))[0]
            val = read_value(f, vtype)
            meta[key] = val
            if isinstance(val, list):
                preview = val[:10]
                print(f"{key}: ARRAY[{len(val)}] sample={preview}")
            else:
                print(f"{key}: {val!r}")

        print("\n--- TENSORS ---")
        tensors = []
        for _ in range(tensor_count):
            name = read_string(f)
            n_dims = struct.unpack("<I", f.read(4))[0]
            dims = struct.unpack(f"<{n_dims}Q", f.read(8 * n_dims))
            ggml_type, offset = struct.unpack("<IQ", f.read(12))
            tname = GGML_TYPES.get(ggml_type, f"UNKNOWN({ggml_type})")
            tensors.append((name, dims, tname, offset))
            print(f"{name:40s} dims={dims!s:20s} type={tname:8s} offset={offset}")

        tensor_names = {t[0] for t in tensors}
        print("\n--- SUMMARY ---")
        print("Has output.weight:", "output.weight" in tensor_names)
        print("Has token_embd.weight:", "token_embd.weight" in tensor_names)
        tok_list = meta.get("tokenizer.ggml.tokens", [])
        print("vocab_size (len tokens):", len(tok_list))
        scores = meta.get("tokenizer.ggml.scores", [])
        print("has scores:", len(scores) > 0, "sample scores:", scores[:5])
        ttypes = meta.get("tokenizer.ggml.token_type", [])
        print("has token_type:", len(ttypes) > 0, "unique types:", sorted(set(ttypes)) if ttypes else [])


if __name__ == "__main__":
    p = sys.argv[1] if len(sys.argv) > 1 else "oso_es_general_q4 (1).gguf"
    inspect(p)
