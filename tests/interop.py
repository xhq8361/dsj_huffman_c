"""Read-only Python reference interoperability. Never writes into the reference tree."""
import argparse
import hashlib
import random
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

sys.dont_write_bytecode = True
QUEUES = ("heap", "list", "linked", "circular", "doubly", "circular_doubly", "static")
def main():
    p = argparse.ArgumentParser()
    p.add_argument("--reference", type=Path, default=Path("F:/dsj-huffman"))
    p.add_argument("--cli", type=Path, default=Path("build/huf_cli.exe"))
    p.add_argument("--matrix", action="store_true")
    args = p.parse_args()
    sys.path.insert(0, str(args.reference.resolve()))
    import huffman
    import codfile
    from services.codec_service import compress_file, decompress_file
    from services.tree_service import build_selected_tree, selected_codes, decode_selected
    source_files = list(args.reference.glob("*.py")) + list((args.reference / "services").glob("*.py"))
    before = {f: hashlib.sha256(f.read_bytes()).digest() for f in source_files}
    cli = args.cli.resolve()
    combinations = [(q, t) for q in QUEUES for t in ("pointer", "array")] if args.matrix else [("heap", "pointer")]
    rng = random.Random(42)
    samples = {"empty": b"", "single": b"Z" * 1031, "two": b"ABBA" * 311,
               "all256": bytes(range(256)) * 17, "utf8": "哈夫曼 Huffman\r\n中英混排🙂\n".encode() * 113,
               "ties": bytes([0, 1, 2, 2, 3, 3, 4, 4, 4, 4]),
               "random": rng.randbytes(16384)}
    failures = 0
    def command(*a):
        r = subprocess.run([str(cli), *map(str, a)], capture_output=True, encoding="utf-8", errors="replace")
        if r.returncode:
            raise AssertionError(r.stdout + r.stderr)
    with tempfile.TemporaryDirectory(prefix="interop-", dir=cli.parent) as tmp:
        folder = Path(tmp)
        for name, data in samples.items():
            for q, t in combinations:
                try:
                    stem = folder / f"{name}-{q}-{t}"
                    src = stem.with_suffix(".txt")
                    pycod, ccod = Path(str(stem) + "-py.cod"), Path(str(stem) + "-c.cod")
                    restored = Path(str(stem) + "-restored.bin")
                    src.write_bytes(data)
                    freqs = Counter(data)
                    tree = build_selected_tree(freqs, q, t)
                    codes = selected_codes(tree)
                    assert codes == huffman.build_codes(huffman.build_tree(freqs))
                    payload, padding = huffman.encode(data, codes)
                    codfile.write_cod(pycod, freqs, codfile.calculate_crc32(data), payload, padding)
                    command("decode", pycod, restored, "--queue", q, "--tree", t)
                    command("encode", src, ccod, "--queue", q, "--tree", t)
                    parsed = codfile.read_cod(ccod)
                    decoded = decode_selected(parsed.payload, tree, parsed.original_length, parsed.padding)
                    codfile.verify_crc32(decoded, parsed.crc)
                    expected = hashlib.sha256(data).digest()
                    assert hashlib.sha256(restored.read_bytes()).digest() == expected
                    assert hashlib.sha256(decoded).digest() == expected
                    assert ccod.read_bytes() == pycod.read_bytes(), "COD bytes differ"
                    if name in ("empty", "single", "two", "utf8"):
                        service_cod = Path(str(stem) + "-service.cod")
                        service_out = Path(str(stem) + "-service.txt")
                        compress_file(src, service_cod, q, tree_type=t)
                        decompress_file(ccod, service_out, queue_type=q, tree_type=t)
                        assert service_cod.read_bytes() == ccod.read_bytes()
                        assert hashlib.sha256(service_out.read_bytes()).digest() == expected
                    print(f"PASS {name:8} {q:16} {t:7} Python<->C SHA256 + identical COD")
                except Exception as e:
                    failures += 1
                    print(f"FAIL {name} {q}/{t}: {e}")
    assert all(hashlib.sha256(f.read_bytes()).digest() == digest for f, digest in before.items())
    print(f"Reference source unchanged. {len(samples) * len(combinations) - failures} passed, {failures} failed.")
    return bool(failures)
if __name__ == "__main__":
    sys.exit(main())
