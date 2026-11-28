"""FutoXBoard non-commercial research port; see LICENSE.md.
Powered by FUTO Swipe technology when running original model inference.
No network, real typing data or model redistribution.
"""
import argparse
import hashlib
import json
from pathlib import Path

NAME = "honorable_sturgeon"
SHAPES = {"features": [1, 2, 64], "layout_keys": [1, 64, 2],
          "layout_mask": [1, 64]}
OUTPUTS = [(1, 32, 65), (1, 32, 64), (1, 32, 1)]

def validate(root):
    model = root / NAME
    meta = json.loads((model / "metadata.json").read_text(encoding="utf-8"))
    if meta.get("kind") != "encoder" or meta.get("input_shapes") != SHAPES:
        raise ValueError("unexpected upstream encoder contract")
    if meta.get("max_keys") != 64:
        raise ValueError("unexpected key capacity")
    path = model / "model_fp32.pte"
    size = meta["file_sizes"][path.name]
    if not isinstance(size, int) or not 0 < size <= 16*1024*1024:
        raise ValueError("unexpected model size")
    if path.stat().st_size != size:
        raise ValueError("model absent, truncated or still an LFS pointer")
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest != meta["file_hashes"][path.name]:
        raise ValueError("model SHA-256 mismatch")
    print("Original FUTO Swipe encoder integrity PASS:", digest)
    return path

def infer(path):
    import torch
    from executorch.runtime import Runtime
    # Synthetic trajectory across three keys. This only tests actual model
    # execution and tensor contract, not recognition accuracy or language.
    x = torch.linspace(0.15, 0.85, 64)
    y = torch.full((64,), 0.5)
    features = torch.stack((x, y)).unsqueeze(0).contiguous()
    keys = torch.zeros((1, 64, 2), dtype=torch.float32)
    keys[0,:3] = torch.tensor([[0.15,0.5],[0.5,0.5],[0.85,0.5]])
    mask = torch.zeros((1,64), dtype=torch.bool)
    mask[0,:3] = True
    program = Runtime.get().load_program(str(path))
    method = program.load_method("forward")
    outputs = method.execute((features,keys,mask))
    if len(outputs)!=3 or [tuple(t.shape) for t in outputs] != OUTPUTS:
        raise ValueError("unexpected inference output shapes")
    emission, coeff, gate = outputs
    if not torch.isfinite(emission[..., [0,1,2,64]]).all():
        raise ValueError("nonfinite active emissions")
    if not torch.isfinite(coeff).all() or not torch.isfinite(gate).all():
        raise ValueError("nonfinite encoder features")
    print("Original FUTO Swipe CPU inference PASS")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--infer", action="store_true")
    args = parser.parse_args()
    path = validate(args.root)
    if args.infer:
        infer(path)
