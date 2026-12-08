# Changelog

## Unreleased

- Inputs and outputs lessons 1 to 3: read a digital input with the camera's input port event (`io_input`), switch an output with VAPIX from inside the app, with its own service account, libcurl and the I/O port management API (`io_output`), and let an input switch an output, following, inverted or as a pulse (`io_link`).
- Builds for `aarch64` and `armv7hf`. Device tests are written for an AXIS P7304 with output 2 wired to input 1, and an AXIS D6310; they haven't run yet.
