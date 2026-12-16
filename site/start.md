---
title: Inputs and outputs
---

## What you'll build

Three small apps for the camera's digital inputs and outputs:

1. **Read an input.** The app hears the camera's input port event, and knows whether a door contact or a button is active.
2. **Switch an output.** The app switches a relay with VAPIX, the camera's own HTTP API, called from inside the app, and makes it pulse.
3. **An input switches an output.** The classic "door contact turns on the light", with your own logic in between: follow, invert or pulse.

## Before you start

Do [Foundations lessons](https://axis.mohome.net/Axis_ACAP_Tutorials/) 0 to 3 first (lesson 5, debugging, and lesson 6, coding with an AI assistant, are recommended too). This track uses the same computer setup, `build.sh`, `cam.sh` and `camera.env`, and builds on settings and events.

You need an Axis device with AXIS OS 11.11 up to 13 and I/O ports: a digital input for lessons 1 and 3, an output for lessons 2 and 3. Many cameras have one input and one output on a small terminal block; the datasheet lists them under *I/O* or *Connectors*. If your camera only accepts HTTPS, as new AXIS OS 13 cameras do, use `https://` and `-k` in the `curl` commands, as [Foundations lesson 0](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/) explains.

For the input, a switch or a piece of wire is enough. For the output, a small lamp or an LED with its own power supply, or just the port's state on the camera's web page.

## Try it first

Every lesson in this track is also published as a **signed, ready-to-install package** on the [releases page](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO/releases). Install one from the camera's web interface (**Apps -> Add app**) to see what the lesson does before you build it yourself. Signed packages install on AXIS OS 12 and 13 without Developer Mode. Before you install your own build of the same lesson, remove the signed one (**Apps -> (app menu) -> Delete**): the two have different vendor IDs, and the camera won't replace one with the other (`Error: 27`).

## Input, output, active

| | Input | Output |
| --- | --- | --- |
| What it is | A contact the camera watches: a door contact, a button, a motion sensor's relay | A switch the camera controls, often a relay: a lamp, a door lock, a siren |
| Circuit | **Open** or **closed** | **Open** or **closed** |
| Normal state | The circuit state when nothing happens, set in **System -> Accessories -> I/O ports** | The circuit state when the output is off |
| **Active** | The circuit is *not* in its normal state | The camera has switched it away from its normal state |

Apps and rules work with **active** and **inactive**, so the same app works whether a door contact opens or closes when the door opens: the normal state on the web page says which.
