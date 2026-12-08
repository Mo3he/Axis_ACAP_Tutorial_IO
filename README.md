# ACAP Tutorials: Inputs and outputs

[![Build](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO/actions/workflows/build.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO/actions/workflows/build.yml)
[![License](https://img.shields.io/github/license/Mo3he/Axis_ACAP_Tutorial_IO?style=flat)](LICENSE)
[![Super-Linter](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO/actions/workflows/super-linter.yml/badge.svg)](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO/actions/workflows/super-linter.yml)
[![Sponsor](https://img.shields.io/badge/Sponsor%20My%20Work-EA4AAA?style=flat&logo=github&logoColor=white)](https://github.com/sponsors/Mo3he)
[![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-FFDD00?style=flat&logo=buy-me-a-coffee&logoColor=black)](https://www.buymeacoffee.com/mo3he)

Hands-on tutorials for the digital inputs and outputs of Axis cameras with [ACAP](https://developer.axis.com/acap/): read a door contact or a button, switch a relay, and connect the two with your own logic. Every lesson is a small app in C.

**[Read the tutorials](https://axis.mohome.net/Axis_ACAP_Tutorial_IO/)**

-----
> **Disclaimer:** Independent, community-developed tutorials. Not an official
> Axis product and not affiliated with, endorsed by, or supported by Axis
> Communications AB. Use at your own risk.

## Overview

This is the Inputs and outputs track of the [ACAP tutorials](https://github.com/Mo3he/Axis_ACAP_Tutorials). Do the Foundations lessons there first: this track uses the same setup, `build.sh`, `cam.sh` and `camera.env`.

| Lesson | You learn to |
| --- | --- |
| [1. Read an input](lessons/01-read-input/README.md) | Subscribe to the camera's input port event, and know an input's state at any time |
| [2. Switch an output](lessons/02-drive-output/README.md) | Call VAPIX from inside the app with its own account, and switch a relay or make it pulse |
| [3. An input switches an output](lessons/03-input-drives-output/README.md) | Put your own logic between a door contact and a light: follow, invert or pulse |

## Compatibility

| | |
| --- | --- |
| AXIS OS | 11.11 up to 13. AXIS OS 13 needs [Developer Mode](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/) for apps you build yourself. |
| Devices | Any Axis camera or I/O device with a digital input (lessons 1 and 3) and an output (lessons 2 and 3). The camera's datasheet lists them under *I/O* or *Connectors*. |
| Architectures | `aarch64` (default) and `armv7hf` (`ARCH=armv7hf ./build.sh`). |
| Tested on | AXIS P7304 (ARTPEC-7, `armv7hf`) with AXIS OS 11.11, with output 2 wired to input 1, and AXIS D6310 with AXIS OS 12: every lesson passed its device tests. |
| Your computer | Windows 10/11 (WSL 2), Linux, macOS (Intel and Apple silicon), with Docker or Podman |

## Installation

Set up your computer and camera with [Foundations lesson 0](https://axis.mohome.net/Axis_ACAP_Tutorials/00-setup/), then build any lesson:

```sh
cd ~/acap
git clone https://github.com/Mo3he/Axis_ACAP_Tutorial_IO.git
cd Axis_ACAP_Tutorial_IO/lessons/01-read-input
./build.sh
cam.sh install build/IO_1_Input_1_0_0_aarch64.eap
cam.sh start io_input
```

Signed, ready-to-install packages of every lesson are published on the [releases page](https://github.com/Mo3he/Axis_ACAP_Tutorial_IO/releases).

### With an AI assistant

The repository is set up for VS Code and AI coding assistants such as GitHub Copilot: [`AGENTS.md`](AGENTS.md) tells an assistant how the lessons build and run, `tools/sdk-headers.sh` copies the SDK's header files into `.sdk/` for code completion, and `.vscode/` has tasks to build, install and read the log. Every lesson ends with a *Build it with AI* section. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) explains it all; run `tools/sdk-headers.sh` once in this repository too.

## Configuration

Each lesson app is configured through its settings in the camera's web interface (**Apps -> (app) -> Settings**) or with `cam.sh set`: which input and output port to use, and what the output does. Ports are numbered from 1, as on the camera's web page. The lesson pages describe every setting. The tools read the same environment variables as in the [Foundations repository](https://github.com/Mo3he/Axis_ACAP_Tutorials#configuration).

## Ports & security

- The apps open **no network ports**.
- Lessons 2 and 3 call the camera's own VAPIX API on `127.0.0.12`, an address only apps on the camera can reach, with a service account the camera creates for the app at every start. The account's password is kept in memory only, never in a file or a log.
- An output can switch real equipment, such as a door lock or a siren. Check what is wired to it before you run lessons 2 and 3, and use a relay or a lamp you can watch while you learn. The apps switch their output off when they stop.
- All apps run as the camera's unprivileged app user, never as root.

## How it works

```text
Axis_ACAP_Tutorial_IO/
├── build-all.sh          maintainers: build every lesson into ./out (releases, CI)
├── lessons/NN-name/      one self-contained app per lesson
│   ├── README.md         the lesson text (also rendered on the website)
│   ├── build.sh          builds this lesson into ./build (identical in every lesson)
│   ├── Dockerfile        builds the app in the ACAP Native SDK image
│   └── app/              manifest.json, LICENSE, Makefile, C code
├── tools/
│   ├── cam.sh            install, start, stop, logs and settings over VAPIX
│   ├── devtest.sh        installs every lesson on real cameras and checks it starts
│   └── build-site.mjs    builds the website in docs/ from the lesson READMEs
├── site/                 website config, start page and styles
└── docs/                 the generated website (served at axis.mohome.net)
```

## Build from source

```sh
lessons/02-drive-output/build.sh             # one lesson, into lessons/02-drive-output/build
./build-all.sh                               # every lesson, both architectures, into ./out
RUNTIME=podman ./build-all.sh                # force Podman
```

### Website

```sh
npm ci
npm run site
```

Commit the regenerated `docs/` together with the change.

### Releases

```sh
VENDOR='<maintainer vendor>' VENDOR_ID=<maintainer vendorId> ./build-all.sh
tools/devtest.sh out 'user:password@camera1'
```

The packages and `out/device-tests.json` go on a draft GitHub release, which the maintainer's signing tools sign and publish. See [CONTRIBUTING.md](CONTRIBUTING.md) to add a lesson.

## Links

- Tutorials website: <https://axis.mohome.net/Axis_ACAP_Tutorial_IO/>
- Foundations: <https://axis.mohome.net/Axis_ACAP_Tutorials/>
- ACAP documentation: <https://developer.axis.com/acap/>
- I/O port management API: <https://developer.axis.com/vapix/network-video/io-port-management/>
- ACAP Native SDK examples: <https://github.com/AxisCommunications/acap-native-sdk-examples>
- More Axis projects: <https://axis.mohome.net/>
- Axis Communications: <https://www.axis.com/>

## License

The code and text in this repository are licensed under BSD 3-Clause (see [LICENSE](LICENSE)). See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
