---
title: An input switches an output
summary: The classic "door contact turns on the light", with your own logic in between. Follow the input, invert it, or send a timed pulse each time it becomes active.
time: 30 to 60 minutes
needs: Lessons 1 and 2, a camera with an input and an output
code: yes
---

# Lesson 3: An input switches an output

## What you'll learn

- How to put lessons 1 and 2 together: an event in, a VAPIX request out
- How to know the input's state at the start with `getPorts`, and keep the output in step with it
- When to use the Axis device's own rules, and when an app is worth it

## The idea

A door contact on the input, a light on the output: when the door opens, the light goes on. This app does exactly that, with a choice of how, the `Mode` setting:

| Mode | The output |
| --- | --- |
| `follow` | Is active while the input is active: the light is on while the door is open |
| `invert` | Is active while the input is *not* active: a "door closed" lamp |
| `pulse` | Is active for `PulseMs` each time the input becomes active: a buzzer that beeps once per visitor |

> [!TIP]
> The Axis device can do the simple cases without any code: in **System -> Events -> Rules**, a rule with the condition **I/O -> Digital input is active** and the action **Toggle I/O while the rule is active** is the `follow` mode.
>
> An app is worth it when the logic gets more interesting: only at night, only after the door has been open for a minute, only when the camera's analytics also see a person, or with a count kept between events.

The [solution builder](https://axis.mohome.net/Axis_ACAP_Tutorials/builder/) starts from the same shape: an input or an analytics result on one side, an output on the other, and your logic in between.

The settings:

| Setting | Default | Means |
| --- | --- | --- |
| `InputPort` | `1` | The input to watch, numbered from 1 as on the web page |
| `OutputPort` | `2` | The output to switch |
| `Mode` | `follow` | `follow`, `invert` or `pulse` |
| `PulseMs` | `1000` | How long a pulse lasts in `pulse` mode, in milliseconds |

![A door contact is wired to input port 1. When it changes, the camera's event system sends a Digital input port event to your app, io_link, which decides with follow, invert or pulse, and sets output port 2 with a VAPIX request. The output is wired to a light, relay or buzzer.](images/how-it-works.webp)

## Build, install and run

Set up the input as in [lesson 1](../01-read-input/README.md) and the output as in [lesson 2](../02-drive-output/README.md), and stop lesson 2's app if it still runs (`cam.sh stop io_output`): two apps switching the same output fight over it.

If you opened a new terminal, load `camera.env` first. Then go to this lesson's folder, and build, install and start the app:

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorial_IO/lessons/03-input-drives-output
./build.sh
cam.sh install build/IO_3_Input_to_Output_1_0_1_aarch64.eap
cam.sh start io_link
cam.sh logs io_link
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorial_IO/lessons/03-input-drives-output
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/IO_3_Input_to_Output_1_0_1_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=io_link"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i io_link
```
<!-- /tabs -->

## What you should see

At the start, the app puts the output in step with the input. On our camera:

```text
io_link[257686]: Got a VAPIX account from the camera
io_link[257686]: Settings: InputPort=1 OutputPort=2 Mode=follow PulseMs=1000
io_link[257686]: Input 1: inactive -> output 2: inactive
```

Open the door, or press the button: the light goes on, and off again when you let go. (If your output is wired to the input, switch the output by hand.)

```text
io_link[257686]: Input 1: active -> output 2: active
io_link[257686]: Input 1: inactive -> output 2: inactive
```

Now try the other modes. Run one, then the other:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set io_link Mode invert
cam.sh set io_link Mode pulse
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.io_link.Mode=invert
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.io_link.Mode=pulse
```
<!-- /tabs -->

> [!NOTE]
> Wait a few seconds after the app starts before you change a setting. In the first second or two the camera can save the new value without telling the app. A new `Settings:` line in the log shows that the app has it. If none comes, restart the app: it reads all settings when it starts.

With `invert`, the light is on until you press the button. This log is from `invert` mode:

```text
io_link[257686]: Settings: InputPort=1 OutputPort=2 Mode=invert PulseMs=1000
io_link[257686]: Input 1: inactive -> output 2: active
io_link[257686]: Input 1: active -> output 2: inactive
io_link[257686]: Input 1: inactive -> output 2: active
```

With `pulse`, each press gives one second of light, however long you hold the button. This log is from `pulse` mode:

```text
io_link[257686]: Settings: InputPort=1 OutputPort=2 Mode=pulse PulseMs=1000
io_link[257686]: Input 1: inactive
io_link[257686]: Output 2: inactive
io_link[257686]: Input 1: active -> output 2: pulse of 1000 ms
io_link[257686]: Input 1: inactive
```

## How the code works

The app is [`app/main.c`](app/main.c). It is C. It has four parts. Most of it is lessons 1 and 2: the same subscription, the same VAPIX account, `port_api()`, `setPorts` and `setStateSequence`. What's new is small.

### 1. The input's state at the start

The app doesn't wait for the input to change. One `getPorts` request, which lesson 2 used for the output, also has the input's state: active when its `state` isn't its `normalState`.

```c
app->input_state = g_strcmp0(state, normal) != 0;
```

`read_ports()` runs at the start and after every setting change, so the output is right from the first moment, and when you pick another input.

### 2. Only real changes

The event may tell the app a state it already knows from `getPorts`. The callback only reacts when the state is new:

```c
} else if (port == app->input - 1 && (active ? 1 : 0) != app->input_state) {
    app->input_state = active ? 1 : 0;
    react(app, TRUE);
}
```

### 3. The logic

`react()` is the one place that decides what the output does:

```c
case MODE_FOLLOW:
case MODE_INVERT: {
    gboolean on = app->mode == MODE_FOLLOW ? active : !active;
```

`follow` and `invert` set the output to a state. The `pulse` case looks like this:

```c
case MODE_PULSE:
    if (changed && active) {
        if (pulse_output(app)) {
```

`pulse` only acts on a change *to* active, and leaves the rest to `setStateSequence`, so holding the button down gives one pulse, not a long one. At the start, or after a setting change, the app only switches the output off in `pulse` mode: nothing was activated.

Your own logic goes here: check the time, count, wait, or ask another sensor.

### 4. Switching off

When the app stops, or `OutputPort` changes, it switches the old output off first. A relay that stays on after its app has gone is a surprise nobody wants.

## Try it yourself

1. **Delay.** In `follow` mode, switch the output off 10 seconds after the input becomes inactive, not at once. A `g_timeout_add_seconds()` timer, canceled with `g_source_remove()` if the input becomes active again, does it.
2. **Debounce.** React only when the input has been steady for 50 ms (lesson 1, *If something goes wrong*). In code: start a 50 ms timer at each change, cancel it if the input changes again, and react only when the timer runs out.
3. **Toggle.** A new mode, `toggle`: each press switches the output on or off, like a stairwell light switch.
4. **Two outputs.** Pulse a second output too, `OutputPort2`, for a light and a buzzer.

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
In lessons/03-input-drives-output/app/main.c, why does pulse mode give one pulse when the button is held down, and what happens to the output when the app stops?
```

**Change it.** This is exercise 3 from *Try it yourself*. In **Agent** mode:

```text
In lessons/03-input-drives-output, add a fourth Mode, toggle: each time the input becomes active, the output switches from off to on or from on to off. Add it to the Mode setting in manifest.json too. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- `toggle` acts only when the input *becomes* active, like `pulse`, not at the start or when it becomes inactive.
- The new mode is in `MODE_NAMES` and in the manifest's `enum`, with the same name. The manifest line looks like `enum:follow|Follow, invert|Invert, pulse|Pulse`, so the new entry is `toggle|Toggle`.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
In toggle mode the output switches twice per press. Here is the log:
<paste the log lines>
```

## If something goes wrong

<details>
<summary><code>Port 1 is not an input</code> or <code>Port 2 is not an output</code></summary>

Check the ports' directions in **System -> Accessories -> I/O ports**, and `InputPort` and `OutputPort` with `cam.sh params io_link`.

</details>

<details>
<summary><code>Could not get a VAPIX account</code></summary>

See [lesson 2](../02-drive-output/README.md#if-something-goes-wrong). This app's account is `io-link`: letters, digits and dashes only.

</details>

<details>
<summary>The output flickers on and off by itself</summary>

The output is wired back to the input, so in `invert` mode each change causes the next. Use another output, or `follow`.

</details>

<details>
<summary>The output sometimes does what lesson 2's settings say</summary>

Lesson 2's app still runs. Stop it with `cam.sh stop io_output`. Rules in **System -> Events -> Rules** that switch the same output also interfere.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`axevent/subscribe_to_events`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/axevent/subscribe_to_events): subscribing to the camera's events.
- [`vapix`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/vapix): VAPIX from inside an app.

## Next

That's the track. To go further, combine the input with what the camera sees: the [solution builder](https://axis.mohome.net/Axis_ACAP_Tutorials/builder/) puts analytics, inputs and outputs together, and the other [tracks](https://axis.mohome.net/Axis_ACAP_Tutorials/#tracks) teach the parts.
