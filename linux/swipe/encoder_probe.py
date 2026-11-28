"""Standalone research probe of the original FUTO Swipe encoder.
No typed text, no desktop connection, no heuristic substitution.
The model must be supplied locally from the pinned FUTO model repository.
"""
import argparse
import hashlib
from pathlib import Path
import numpy as np
import torch
from executorch.runtime import Runtime

def inputs():
    # Synthetic trajectory and alphabet geometry, not a recognition benchmark.
    # Contract: 64 samples, 64 padded key positions and boolean mask.
    letters = "abcdefghijklmnopqrstuvwxyz"
    centers = {}
    for row, line in enumerate(("qwertyuiop", "asdfghjkl", "zxcvbnm")):
        for col, ch in enumerate(line):
            centers[ch] = ((col + 0.5) / len(line), (row + 0.5) / 3)
    coords = np.array([centers[ch] for ch in "cat"], dtype=np.float32)
    t = np.linspace(0, 2, 64)
    xy = np.stack([np.interp(t, [0, 1, 2], coords[:, i]) for i in range(2)])
    features = torch.from_numpy(xy[None].astype(np.float32))
    keys = torch.zeros((1, 64, 2), dtype=torch.float32)
    mask = torch.zeros((1, 64), dtype=torch.bool)
    for i, ch in enumerate(letters):
        keys[0, i] = torch.tensor(centers[ch])
        mask[0, i] = True
    return features, keys, mask

def run(path):
    if not path.is_file() or path.stat().st_size > 16 * 1024 * 1024:
        raise ValueError("missing or oversized encoder")
    print("encoder sha256:", hashlib.sha256(path.read_bytes()).hexdigest())
    runtime = Runtime.get()
    program = runtime.load_program(str(path))
    method = program.load_method("forward")
    args = inputs()
    outputs = method.execute(args)
    expected = ((1, 32, 65), (1, 32, 64), (1, 32, 1))
    if len(outputs) != len(expected):
        raise RuntimeError("unexpected output count")
    for index, (tensor, shape) in enumerate(zip(outputs, expected)):
        if tuple(tensor.shape) != shape:
            raise RuntimeError(f"unexpected shape {index}: {tensor.shape}")
        # Masked emission positions can legitimately be negative infinity.
        tested = tensor[..., :26] if index == 0 else tensor
        if not torch.isfinite(tested).all().item():
            raise RuntimeError(f"nonfinite active output {index}")
        if index == 0 and not torch.isfinite(tensor[..., -1]).all().item():
            raise RuntimeError("nonfinite CTC blank")
    print("Original FUTO Swipe CPU encoder forward PASS (shape and finite active outputs)")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    run(parser.parse_args().model)
