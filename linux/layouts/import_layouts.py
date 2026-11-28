"""FutoXBoard research port. See LICENSE.md.
Load the pinned Apache-2.0 layout submodule, preserving raw YAML semantics.
This is an intermediate representation, not a complete layout renderer.
"""
import argparse
import hashlib
import json
from pathlib import Path
import yaml

LOCALES = ("en_US", "ru", "uk", "lt")
MAX_BYTES = 256 * 1024

def read_yaml(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size > MAX_BYTES:
        raise ValueError("invalid layout file: " + path.name)
    data = path.read_bytes()
    if len(data) > MAX_BYTES:
        raise ValueError("layout too large")
    return yaml.safe_load(data), hashlib.sha256(data).hexdigest()

def load(root):
    root = Path(root).resolve(strict=True)
    mapping, mapping_hash = read_yaml(root / "mapping.yaml")
    selected = {locale: mapping["languages"][locale][0] for locale in LOCALES}
    paths = {}
    for p in root.rglob("*"):
        if p.suffix not in (".yaml", ".yml") or p.stem not in selected.values():
            continue
        if p.is_symlink() or not p.resolve().is_relative_to(root) or p.stem in paths:
            raise ValueError("unsafe or duplicate layout: " + p.stem)
        paths[p.stem] = p
    result = {}
    for locale, layout_id in selected.items():
        p = paths[layout_id]
        document, digest = read_yaml(p)
        if not isinstance(document, dict) or not isinstance(document.get("name"), str):
            raise ValueError("invalid keyboard definition")
        rows = document.get("rows")
        if not isinstance(rows, list) or not 1 <= len(rows) <= 10:
            raise ValueError("invalid keyboard rows")
        if not 1 <= sum(isinstance(row, dict) and "letters" in row for row in rows) <= 8:
            raise ValueError("invalid letter row count")
        result[locale] = {"id": layout_id, "source": p.relative_to(root).as_posix(),
                          "sha256": digest, "definition": document}
    return {"schema": 1, "mapping_sha256": mapping_hash, "layouts": result}

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    args = parser.parse_args()
    print(json.dumps(load(args.root), ensure_ascii=False, sort_keys=True, indent=2,
                     allow_nan=False))
