# FUTO Swipe integration (non-commercial research)
 
Original upstream C++ library: https://gitlab.futo.org/keyboard/swipe-library
Original model repository: https://huggingface.co/futo-org/futo-swipe
Weights license: https://huggingface.co/futo-org/futo-swipe/blob/main/LICENSE.md

The Android fork already pins the model repository at java/assets/futo-swipe.
Do not replace the pin with main or redistribute weights in this research PR.
When using the model, preserve the required visible attribution:
Powered by FUTO Swipe technology.

The encoder honorable_sturgeon uses ExecuTorch and accepts normalized touch
coordinates, key coordinates and a key mask. It supports different layouts.
magic_macaw and hungry_jellyfish are optional English-specific refinements.
Do not claim multilingual accuracy based on the English model.

The probe validates original model bytes against the pinned metadata, and
optionally runs actual CPU inference with an already installed compatible
PyTorch/ExecuTorch runtime. It does not use real typing input. A passing
integrity check is not proof of inference or swipe recognition.

    python3 linux/swipe/probe.py java/assets/futo-swipe
    python3 linux/swipe/probe.py java/assets/futo-swipe --infer

Use the upstream C++ library for production preprocessing, inference and
lexicon-constrained decoding once its exact sources and build dependencies
are verified. Do not implement a competing approximation in its place.
The system IME still uses taps only; no model is connected to the live input
session. Unknown and sensitive content must never invoke prediction.
