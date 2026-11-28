# Wayland backend (research plan)
 
KWin/Plasma Keyboard uses input-method-unstable-v1, not arbitrary global key injection. Reference: https://github.com/KDE/plasma-keyboard and https://wayland.app/protocols/input-method-unstable-v1 .
 
The new session gate is transport-independent, not a Wayland client. The Qt probe is also not a system keyboard. The actual device protocol has not been checked yet: USB SSH was unreachable during inspection.

Next integration:
- use the compositor-selected IME process and its authorized Wayland connection;
- bind input_method_v1 and input_panel_v1 only where offered, create the input panel role before any conflicting surface role;
- accept activate/deactivate and match exact context object identity; destroy obsolete contexts;
- forward content type, reset and commit_state to the session gate; default to no prediction until a known non-sensitive content type;
- never forward password/PIN/sensitive surrounding text to the engine, and discard asynchronous candidates on generation/revision change;
- commit only explicit user input or explicitly accepted candidates on the live context, using the latest serial; no keyboard grab or fake-input fallback;
- deletion offsets and cursor positions are UTF-8 bytes, not Qt UTF-16 indices; validate boundaries before use.
 
The gate tests serial zero, repeated serials, wraparound, reset, deactivate/reactivate, and sensitive/unknown content type. It does not test a live compositor, keyboard visibility or the actual protocol transport. Keep Maliit installed and selected until a separate real-device acceptance test passes.
