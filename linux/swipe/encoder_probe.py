"""Standalone research probe of the original FUTO Swipe encoder.
No typed text, no desktop connection, no heuristic substitution.
The model must be supplied locally from the pinned FUTO model repository.
"""
import argparse
import hashlib
import json
import platform
import statistics
import time
import resource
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

def run(path, benchmark=0):
    if not path.is_file() or path.stat().st_size > 16 * 1024 * 1024:
        raise ValueError("missing or oversized encoder")
    print("encoder sha256:", hashlib.sha256(path.read_bytes()).hexdigest())
    started = time.perf_counter_ns()
    runtime = Runtime.get()
    program = runtime.load_program(str(path))
    method = program.load_method("forward")
    load_ms = (time.perf_counter_ns() - started) / 1e6
    args = inputs()
    started = time.perf_counter_ns()
    outputs = method.execute(args)
    first_ms = (time.perf_counter_ns() - started) / 1e6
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
    if benchmark:
        # Verify a changed trajectory influences the real model output.
        alternate = (args[0].flip(-1).contiguous(), args[1], args[2])
        reference = outputs[0][..., :26].clone()
        other = method.execute(alternate)[0][..., :26].clone()
        if not torch.isfinite(other).all() or torch.allclose(reference, other):
            raise RuntimeError("trajectory change did not produce distinct finite emissions")
        for _ in range(5):
            method.execute(args)
        samples = []
        for i in range(benchmark):
            started = time.perf_counter_ns()
            result = method.execute(args if i % 2 == 0 else alternate)
            samples.append((time.perf_counter_ns() - started) / 1e6)
            if len(result) != 3:
                raise RuntimeError("unexpected output count during benchmark")
        ordered = sorted(samples)
        print("FUTO_SWIPE_BENCHMARK", json.dumps({
            "architecture": platform.machine(),
            "iterations": benchmark,
            "load_ms": round(load_ms, 3),
            "first_forward_ms": round(first_ms, 3),
            "median_forward_ms": round(statistics.median(samples), 3),
            "p95_forward_ms": round(ordered[(95*len(ordered)+99)//100-1], 3),
            "process_peak_rss_kib": resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
            "model_bytes": path.stat().st_size,
            "trajectory_sensitivity": "PASS",
        }, sort_keys=True))

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    parser.add_argument("--benchmark", type=int, default=0, choices=range(0, 201), metavar="0..200")
    args = parser.parse_args()
    run(args.model, args.benchmark)
