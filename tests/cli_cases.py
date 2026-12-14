"""CLI acceptance cases. Each case uses an isolated directory beside the executable."""
import argparse
import hashlib
import os
import random
import struct
import subprocess
import tempfile
from pathlib import Path

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    parser.add_argument("--case", required=True)
    args = parser.parse_args()
    cli = args.cli.resolve()
    def run(*command, error=None):
        r = subprocess.run([str(cli), *map(str, command)], capture_output=True, encoding="utf8", errors="replace")
        if error is None:
            assert r.returncode == 0, r.stdout + r.stderr
        else:
            assert r.returncode != 0 and f"error {error}:" in r.stderr, (r.returncode, r.stdout, r.stderr)
        return r
    with tempfile.TemporaryDirectory(prefix="cli-test-", dir=cli.parent) as tmp:
        folder = Path(tmp)
        source, cod, restored = (folder / n for n in ("source.bin", "archive.cod", "restored.bin"))
        samples = {
            "empty": b"", "single": b"Z" * 1031, "two": b"ABBA" * 311,
            "all256": bytes(range(256)) * 17,
            "utf8": "中英混排 Huffman\r\n🙂\t".encode() * 73,
            "large": random.Random(42).randbytes(8 * 1024 * 1024),
            "unicode_paths": "中文路径 🙂\r\n".encode() * 41,
        }
        name = args.case
        if name in samples:
            data = samples[name]
            if name == "unicode_paths":
                folder = folder / "中文 空格 🙂"; folder.mkdir()
                source, cod, restored = (folder / n for n in ("源文件.txt", "压缩.cod", "还原.txt"))
            source.write_bytes(data)
            for q, t in (("heap", "pointer"), ("static", "array")):
                run("encode", source, cod, "--queue", q, "--tree", t)
                run("decode", cod, restored, "--queue", q, "--tree", t)
                assert hashlib.sha256(restored.read_bytes()).digest() == hashlib.sha256(data).digest()
                if name == "empty":
                    assert cod.read_bytes() == b"HUF1\x01" + bytes(12)
                cod.unlink(); restored.unlink()
        elif name == "output_conflict":
            source.write_bytes(b"ABBAABBA"); cod.write_bytes(b"KEEP")
            run("encode", source, cod, error=-5)
            assert cod.read_bytes() == b"KEEP"
            run("encode", source, source, error=-5)
            assert source.read_bytes() == b"ABBAABBA"
            alias = folder / "hardlink.cod"; os.link(source, alias)
            run("encode", source, alias, error=-5)
            assert source.read_bytes() == b"ABBAABBA"
            cod.unlink(); run("encode", source, cod)
            restored.write_bytes(b"KEEP")
            run("decode", cod, restored, error=-5)
            assert restored.read_bytes() == b"KEEP"
        elif name == "invalid_options":
            source.write_bytes(b"A")
            run("encode", source, cod, "--queue", "bogus", error=-15)
            run("encode", source, cod, "--tree", "bogus", error=-16)
            run("encode", folder / "missing", cod, error=-3)
            run("encode", source, folder / "missing" / "out.cod", error=-4)
            for option in (("--repeat", "0"), ("--repeat", "-1"), ("--seed", "oops"), ("--unexpected", "1")):
                assert subprocess.run([str(cli), "bench", *option], capture_output=True).returncode != 0
            assert not cod.exists()
        else:
            source.write_bytes(b"ZZZ" if name.startswith("padding") or name == "single_bits" else b"ABBAABBA")
            run("encode", source, cod)
            data = bytearray(cod.read_bytes())
            count = struct.unpack_from(">H", data, 6)[0]
            check = 12 + 5 * count
            error = -10
            if name == "bad_magic": data[0] ^= 0x10; error = -7
            elif name == "bad_version": data[4] = 2; error = -8
            elif name == "bad_crc": data[check] ^= 1; error = -14
            elif name == "reserved": data[5] = 1
            elif name == "symbol_count": data[6:8] = struct.pack(">H", 257)
            elif name == "duplicate": data[17] = data[12]
            elif name == "zero_frequency": data[13:17] = bytes(4); error = -11
            elif name == "frequency_mismatch": data[8:12] = struct.pack(">I", 9); error = -11
            elif name == "frequency_content":
                data[13:17], data[18:22] = struct.pack(">I", 3), struct.pack(">I", 5); error = -11
            elif name == "padding_bits": data[-1] |= 1; error = -12
            elif name == "padding_range": data[check + 4] = 8; error = -12
            elif name == "single_bits": data[-1] |= 0x80; error = -13
            elif name == "truncated":
                for end in range(len(data)):
                    cod.write_bytes(data[:end])
                    run("decode", cod, restored, error=-7 if end < 4 else -9 if end < check + 5 else -13)
                    assert not restored.exists()
                print("PASS truncated at every byte"); return
            elif name == "extra_payload": data.append(0); error = -13
            elif name == "empty_metadata":
                source.write_bytes(b""); cod.unlink(); run("encode", source, cod)
                data = bytearray(cod.read_bytes()); data[12] = 1
            else: raise AssertionError(f"Unknown case: {name}")
            cod.write_bytes(data)
            for t in ("pointer", "array"):
                run("decode", cod, restored, "--tree", t, error=error)
                assert not restored.exists(), "corrupt input published an output"
    print("PASS", args.case)

if __name__ == "__main__":
    main()
