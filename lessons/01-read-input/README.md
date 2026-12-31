---
title: Read an input
summary: Subscribe to the camera's input port event, and log when a door contact or a button becomes active. Set up the port on the camera's web page first.
time: 30 to 60 minutes
needs: Foundations lessons 0 to 3, a camera with a digital input
code: yes
---

# Lesson 1: Read an input

## What you'll learn

- What a **digital input** is, and what **open**, **closed**, **normal state** and **active** mean
- How to set up an input port in the camera's web interface
- How to **subscribe** to one of the camera's own events with axevent, the other half of [Foundations lesson 3](https://axis.mohome.net/Axis_ACAP_Tutorials/03-events/)
- Why the event counts ports from 0 when the web page counts from 1

## The idea

A **digital input** is a pair of pins on the Axis device that it watches: a door contact or a push button connects them when it is pressed or closed. The circuit is either **open** (not connected) or **closed** (connected).

Which of the two means "something happened" depends on what you wire up: a door contact may close when the door opens, or open. So each port has a **normal state**, the circuit state when nothing happens. When the circuit leaves its normal state, the input is **active**. Apps and rules only see active and inactive, so they work the same with either kind of contact.

The Axis device already watches its inputs, and sends an event whenever one changes: the **Digital input port** event. In the rule editor it's the condition **I/O -> Digital input is active**. In Foundations lesson 3 your app *sent* events; here it **subscribes**, and the camera calls the app whenever the event happens. That's all there is to reading an input:

The app has one setting, `InputPort`, the input to watch, numbered from 1 as on the web page, and logs its state: `Input 1: active` or `Input 1: inactive`.

![A door contact or button is wired to input port 1. When it changes, the camera's event system sends a Digital input port event to your app, io_input, which has subscribed to it. The app writes the state to the system log, such as Input 1: active, and you read it with cam.sh logs.](images/how-it-works.webp)

## Set up the input port

Before you write any code, check the port in the camera's web interface. Connect a switch, or a wire you can plug in and out, to the input's two pins: the camera's installation guide shows which they are.

<!-- tabs:install -->
### Web interface

1. Go to **System -> Accessories -> I/O ports**.
2. Find the input, such as **Port 1**. On Axis devices whose ports can be inputs or outputs, set its direction to **Input**.
3. Set **Normal state** to the state your contact is in when nothing happens: **Open circuit** for a button that closes when pressed, **Closed circuit** for a door contact that opens when the door opens.
4. Press the button or plug in the wire: the port's state on the page changes.

### curl

**VAPIX** is the Axis device's HTTP API, and `portmanagement.cgi` is its input and output port service ([I/O port management](https://developer.axis.com/vapix/network-video/io-port-management/)). Lesson 2 uses it too.

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -H 'Content-Type: application/json' \
  "http://$CAM/axis-cgi/io/portmanagement.cgi" \
  -d '{"apiVersion":"1.0","method":"getPorts"}'
```

The answer lists every port with its `direction`, `state` and `normalState`. Here `port` counts from 0: `"0"` is the web page's Port 1. The input is active when `state` isn't `normalState`. To set the normal state, send `setPorts`:

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -H 'Content-Type: application/json' \
  "http://$CAM/axis-cgi/io/portmanagement.cgi" \
  -d '{"apiVersion":"1.0","method":"setPorts","params":{"ports":[{"port":"0","normalState":"open"}]}}'
```
<!-- /tabs -->

> [!NOTE]
> Some Axis devices also have **supervised** inputs. With two resistors at the contact, the device can tell a cut or a shorted cable from an open or closed contact, so nobody can defeat a door contact by cutting its wire. Those inputs send their own event, **Supervised input port**, with more states. This lesson uses the plain one.

## Build, install and run

If you opened a new terminal, load `camera.env` first. If you haven't cloned the lessons yet, run `git clone https://github.com/Mo3he/Axis_ACAP_Tutorial_IO.git` in `~/acap`. Then go to this lesson's folder, and build, install and start the app. `cam.sh` is the helper script from the setup lessons; the curl tab does the same without it.

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorial_IO/lessons/01-read-input
./build.sh
cam.sh install build/IO_1_Input_1_0_1_aarch64.eap
cam.sh start io_input
cam.sh logs io_input
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorial_IO/lessons/01-read-input
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/IO_1_Input_1_0_1_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=io_input"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i io_input
```
<!-- /tabs -->

On a 32-bit Axis device, build with `ARCH=armv7hf ./build.sh` and install the `_armv7hf.eap` package instead (`cam.sh info` shows the architecture).

## What you should see

Two seconds after the start, the app logs its setting and the input's state. On our camera:

```text
io_input[252225]: Settings: InputPort=1
io_input[252225]: Input 1: inactive
```

Press the button, or plug in the wire, and read the log again. (If your output is wired to the input, switching the output changes the input.)

```text
io_input[252225]: Input 1: active
io_input[252225]: Input 1: inactive
```

One line for each change. If your input is on another port, set `InputPort`:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set io_input InputPort 2
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.io_input.InputPort=2
```
<!-- /tabs -->

> [!NOTE]
> Wait a few seconds after the app starts before you change a setting. In the first second or two the camera can save the new value without telling the app. A new `Settings:` line in the log shows that the app has it. If none comes, restart the app: it reads all settings when it starts.

The app logs `Settings: InputPort=2` and the new input's state at once, without a restart.

## How the code works

Open [`app/main.c`](app/main.c). It has no I/O code at all: the camera does the hardware, and the app only listens to the event.

### 1. Subscribe to an event

A subscription is a set of keys, just like the declaration in Foundations lesson 3, but now it describes the events the app wants to *receive*:

```c
ax_event_key_value_set_add_key_value(set, "topic0", "tns1", "Device", AX_VALUE_TYPE_STRING, &error) &&
ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", "IO", AX_VALUE_TYPE_STRING, &error) &&
ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", "Port", AX_VALUE_TYPE_STRING, &error) &&
ax_event_key_value_set_add_key_value(set, "port", NULL, NULL, AX_VALUE_TYPE_INT, &error) &&
ax_event_key_value_set_add_key_value(set, "state", NULL, NULL, AX_VALUE_TYPE_BOOL, &error) &&
ax_event_handler_subscribe(app->events, set, &app->subscription, on_input_event, app, &error);
```

- The three `topic` keys are the event's topic, `tns1:Device/tnsaxis:IO/tnsaxis:Port`. `tns1` is a prefix that groups event names from ONVIF, a standard for network cameras. `tnsaxis` is the prefix for Axis's own events.
- `port` is the event's **source**: which input it is about. `state` is its **data**: `TRUE` while the input is active.
- A `NULL` value means "any value". The app takes every port and both states, and picks its own port when an event arrives. That way a new `InputPort` setting needs no new subscription.
- `ax_event_handler_subscribe()` registers the callback, `on_input_event()`, with the app as its `user_data`.

To find the keys of any event, ask the camera for its list of events. Run this in the same terminal as the other curl commands:

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -H 'Content-Type: application/soap+xml' \
  "http://$CAM/vapix/services" \
  -d '<s:Envelope xmlns:s="http://www.w3.org/2003/05/soap-envelope"><s:Body><GetEventInstances xmlns="http://www.axis.com/vapix/ws/event1"/></s:Body></s:Envelope>'
```

The answer is long XML. Under `<tnsaxis:IO>`, the `<Port>` element is this event: its `SimpleItemInstance` named `port` lists each input with its display name, such as `Port 1` for the value `0`, and the one named `state` is the data.

### 2. Read the event

```c
if (!ax_event_key_value_set_get_integer(set, "port", NULL, &port, &error) ||
    !ax_event_key_value_set_get_boolean(set, "state", NULL, &active, &error)) {
```

The callback gets the event and takes `port` and `state` out of it. If either is missing, it logs a warning. At the end of the callback:

```c
    ax_event_free(event);
```

The event belongs to the callback, so it must free the event with `ax_event_free()`.

axevent calls the callback on the app's main loop, the `GMainLoop` that `main()` creates and runs, which runs the app's code one piece at a time. So the callback may use the app's data directly.

### 3. Count from 0 or from 1

The event counts ports from 0, the web page from 1. Input 1 sends `port` 0. The app keeps the setting as people count, and converts in one place:

```c
if (port == app->input - 1) {
```

You'll meet the same in lesson 2: VAPIX, the camera's HTTP API, counts from 0 too.

### 4. The state at the start

The input event is **stateful**, like the Switch in Foundations lesson 3: the camera always knows each input's state, and can tell a new subscriber at once.

The app keeps the last state of every port in `states[]`. It logs its input's state two seconds after the start, and whenever `InputPort` changes.

If no event has said anything about the input yet, the app says so, and the state shows as soon as the input changes.

## Try it yourself

1. **Time it.** Log how long the input was active, when it becomes inactive. `g_get_monotonic_time()` gives microseconds.
2. **Count presses.** Keep a counter of how often the input became active, and log it with each change.
3. **Every input.** Log every port's changes, not just `InputPort`'s. Which `port` numbers does your camera send?
4. **A rule instead.** In **System -> Events -> Rules**, make a rule with the condition **I/O -> Digital input is active** that shows text on the video while the input is active. That's the no-code way; your app sees the same event.

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
lessons/01-read-input/app/main.c subscribes to every input port. How does it pick the one in InputPort, and why is the port number one less than the setting?
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/01-read-input, when the input becomes inactive, also log how long it was active, in seconds with one decimal. Use g_get_monotonic_time(). Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- The start time is saved when *this* input becomes active, not when any port does.
- The first event after the start may be the current state, not a change: the time is only logged after an active then an inactive.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The app logs "Input 1: active" but never "inactive" when I release the button. Here is the log:
<paste the log lines>
```

## If something goes wrong

<details>
<summary>The log says <code>Input 1: no state yet</code></summary>

No input event has come for this port yet. Check in **System -> Accessories -> I/O ports** that the port is an **input**: an output sends another event, **Digital output port**, which this app doesn't listen to. Then change the input once; the state shows at the first change.

</details>

<details>
<summary>The state on the web page changes, but the app logs nothing</summary>

`InputPort` is another port. The web page's **Port 1** is `InputPort` 1. See the setting with `cam.sh params io_input`.

</details>

<details>
<summary>Active and inactive are the wrong way round</summary>

The port's **Normal state** doesn't match your contact. Change it in **System -> Accessories -> I/O ports**; the app needs no change.

</details>

<details>
<summary>One press gives several lines</summary>

Mechanical contacts bounce: for a few milliseconds they open and close several times. The camera reports what it sees. An app that counts presses waits until the input has been steady for, say, 50 ms; that's a good exercise for lesson 3.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`axevent/subscribe_to_events`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/axevent/subscribe_to_events): subscribing to several of the camera's events, including the manual trigger, which works like an input.

## Next

The app can see the world; in [lesson 2](../02-drive-output/README.md) it changes it, by switching an **output**.
