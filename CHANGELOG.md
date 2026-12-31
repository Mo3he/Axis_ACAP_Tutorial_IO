# Changelog

## Unreleased

- Lessons 1 and 3 (Input and Input to Output 1.0.1): the apps stop 1 to 2 seconds sooner. They no longer free the event handler at stop, which waits for the stopped main loop.
- All lessons (Input, Output and Input to Output 1.0.1) and the exercise: changing settings shortly after each other could make the app, and the request that changed them, stand still for 20 seconds or more. The app asked the camera for its settings while the camera was sending it the next change. It now keeps the values the camera sends.
- All lessons say what to do when a setting changed right after a start doesn't reach the app: restart it.
- Lesson 2 has a fill-in-the-TODO exercise (*Build it yourself*): the lesson's app with six pieces taken out, each with a hint, and `check.sh`, which shows where your files differ from the lesson's. Made by `tools/exercises.mjs`, as in the Foundations track.

## 1.0.0

- Inputs and outputs lessons 1 to 3: read a digital input with the camera's input port event (`io_input`), switch an output with VAPIX from inside the app, with its own service account, libcurl and the I/O port management API (`io_output`), and let an input switch an output, following, inverted or as a pulse (`io_link`).
- Lessons 2 and 3 ask for their VAPIX account as `io-output` and `io-link`: the camera refuses an account name with an underscore (`InvalidParameterValue`), such as the appName. Found by the device tests.
- Builds for `aarch64` and `armv7hf`. Every lesson passed its device tests on an AXIS P7304 (ARTPEC-7, AXIS OS 11.11) with output 2 wired to input 1, and on an AXIS D6310 (AXIS OS 12). The log samples in the lessons are real lines from the P7304.
