---
title: Switch an output
summary: Switch a relay from your app with VAPIX, the Axis device's own HTTP API, called from inside the app with an account the camera gives it. Then let the camera run timed pulses by itself.
time: 45 to 90 minutes
needs: Lesson 1, a camera with an output port
code: yes
---

# Lesson 2: Switch an output

## What you'll learn

- What an **output port** is, and how its active state follows from its normal state
- How an app calls **VAPIX**, the Axis device's HTTP API, from inside the device, with its own **service account** from D-Bus
- How to send JSON requests with **libcurl** and read the answers with **Jansson**
- How `setStateSequence` lets the camera run a timed **pulse** by itself

## The idea

This is the longest of the three IO lessons: the app talks to the camera over D-Bus and HTTP, and builds JSON. Take it one part at a time.

An **output** is the other direction: a switch the Axis device controls. Often it's a small relay, or a transistor that drives one, which turns a lamp, a door lock or a siren on and off. Like an input, it has an **open** and a **closed** circuit state, and a **normal state**: the state while the output is off. Switching it to the other state makes it **active**.

There is no ACAP library for the I/O ports. An app does what any other program does: it asks the Axis device with **VAPIX**, the HTTP API that the device's own web page uses. The output API is [**I/O port management**](https://developer.axis.com/vapix/network-video/io-port-management/), `io/portmanagement.cgi`, which takes JSON:

```json
{"apiVersion":"1.0","method":"setPorts","params":{"ports":[{"port":"1","state":"closed"}]}}
```

An app can't use your login for this. Instead, the camera makes a **VAPIX service account** for each app that asks, with a new random password at every start, valid only on `127.0.0.12`, an address that only apps on the camera can reach. The app asks for it over **D-Bus**, the message bus that programs on the camera use to talk to each other:

```text
app --D-Bus: GetCredentials--> camera: "<user>:<password>"
app --HTTP POST 127.0.0.12/axis-cgi/io/portmanagement.cgi--> camera --> relay
```

The app's settings:

| Setting | Default | Means |
| --- | --- | --- |
| `OutputPort` | `2` | The output to switch, numbered from 1 as on the web page |
| `Active` | `no` | `yes` switches the output on |
| `PulseEverySeconds` | `0` | `0` is off; otherwise, every `PulseEverySeconds` seconds, flip the output for `PulseMs` |
| `PulseMs` | `500` | How long a pulse lasts, in milliseconds |

![Your app, io_output, first asks the camera over D-Bus for its own VAPIX service account, io-output. Then it sends a setPorts request with that account to the I/O port management API, portmanagement.cgi on 127.0.0.12. The camera switches output port 2, which is wired to a light or relay.](images/how-it-works.webp)

## Set up the output port

Connect something you can see to the output: a small lamp or an LED with its own power supply, through the output's pins (the installation guide shows how; an output switches small loads only, so use a relay for anything bigger). Or connect nothing, and watch the port's state on the web page.

<!-- tabs:install -->
### Web interface

1. Go to **System -> Accessories -> I/O ports**.
2. Find the output, often **Port 2**. On Axis devices whose ports can be inputs or outputs, set its direction to **Output**.
3. Set **Normal state** to the state that means "off" for what you connected, usually **Open circuit**.
4. Click the port's switch: the lamp turns on. Click it again to turn it off.

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -H 'Content-Type: application/json' \
  "http://$CAM/axis-cgi/io/portmanagement.cgi" \
  -d '{"apiVersion":"1.0","method":"getPorts"}'
```

Find the port with `"direction": "output"`. Port 2 on the web page is `"port": "1"` here.
<!-- /tabs -->

> [!WARNING]
> An output can switch real equipment. Check what is connected before you run the app, and don't use a door lock or a siren while you learn.

## Build, install and run

If you opened a new terminal, load `camera.env` first. Then go to this lesson's folder, and build, install and start the app. `cam.sh` is the helper script from the setup lessons; the curl tab does the same without it.

<!-- tabs:install -->
### cam.sh

```sh
cd ~/acap/Axis_ACAP_Tutorial_IO/lessons/02-drive-output
./build.sh
cam.sh install build/IO_2_Output_1_0_1_aarch64.eap
cam.sh start io_output
cam.sh logs io_output
```

### curl

```sh
cd ~/acap/Axis_ACAP_Tutorial_IO/lessons/02-drive-output
./build.sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" -F packfil=@build/IO_2_Output_1_0_1_aarch64.eap \
  "http://$CAM/axis-cgi/applications/upload.cgi"
curl --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/applications/control.cgi?action=start&package=io_output"
curl -s --anyauth -u "$CAM_USER:$CAM_PASS" \
  "http://$CAM/axis-cgi/admin/systemlog.cgi" | grep -i io_output
```
<!-- /tabs -->

## What you should see

On our camera:

```text
io_output[254817]: Got a VAPIX account from the camera
io_output[254817]: Settings: OutputPort=2 Active=no PulseEverySeconds=0 PulseMs=500
io_output[254817]: Output 2: inactive
```

If your output is another port, set `OutputPort` first. Now switch it on:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set io_output Active yes
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.io_output.Active=yes
```
<!-- /tabs -->

> [!NOTE]
> Wait a few seconds after the app starts before you change a setting. In the first second or two the camera can save the new value without telling the app. A new `Settings:` line in the log shows that the app has it. If none comes, restart the app: it reads all settings when it starts.

The lamp turns on, the port's state on the web page changes, and the log says `Output 2: active`. Set `Active` back to `no` to turn it off.

Then let it blink by itself: set `PulseEverySeconds` to `3`. Every three seconds the output flips for half a second:

<!-- tabs:install -->
### cam.sh

```sh
cam.sh set io_output PulseEverySeconds 3
```

### curl

```sh
curl --anyauth -u "$CAM_USER:$CAM_PASS" --get "http://$CAM/axis-cgi/param.cgi?action=update" \
  --data-urlencode root.io_output.PulseEverySeconds=3
```
<!-- /tabs -->

The log shows:

```text
io_output[254817]: Settings: OutputPort=2 Active=no PulseEverySeconds=3 PulseMs=500
io_output[254817]: Output 2: inactive
io_output[254817]: Output 2: pulse of 500 ms
io_output[254817]: Output 2: pulse of 500 ms
```

Only one request leaves the app per pulse: the camera switches the output back by itself, on time. Set `PulseEverySeconds` back to `0` to stop. When you stop the app, it switches the output off:

```text
io_output[254817]: Output 2: inactive
io_output[254817]: Stopped
```

## How the code works

The app is [`app/main.c`](app/main.c). It is C. It has six parts.

### 1. Ask for a VAPIX account

The manifest lists the one D-Bus method the app may call:

```json
"resources": {
  "dbus": {
    "requiredMethods": ["com.axis.HTTPConf1.VAPIXServiceAccounts1.GetCredentials"]
  }
}
```

The app calls it with GIO, GLib's library for D-Bus and more:

```c
GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, &error);
GVariant* result = g_dbus_connection_call_sync(
    bus, "com.axis.HTTPConf1", "/com/axis/HTTPConf1/VAPIXServiceAccounts1",
    "com.axis.HTTPConf1.VAPIXServiceAccounts1", "GetCredentials",
    g_variant_new("(s)", VAPIX_ACCOUNT), G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, -1, NULL,
    &error);
```

The method takes a name for the account, `io-output`, and answers one string, `user:password`.

- The name may only have letters, digits and dashes. The appName `io_output` would be refused for its underscore, so the app has a separate constant, `VAPIX_ACCOUNT`.
- The app keeps the password in memory only, and asks again at every start. The camera forgets the accounts when it restarts.
- The account has administrator rights on `127.0.0.12` and nowhere else.

### 2. A request with libcurl

[libcurl](https://curl.se/libcurl/) is the library behind the `curl` command, and part of the SDK. `setup_curl()` sets what is the same for every request:

- the address
- the login with Basic authentication (fine here: the request never leaves the camera)
- the JSON header
- a function that collects the answer
- a 5-second timeout

`port_api()` adds the body and sends it:

```c
curl_easy_setopt(app->curl, CURLOPT_POSTFIELDS, body);
curl_easy_perform(app->curl);
```

The request runs on the main loop, the one place where the app's code runs one piece at a time, and waits for the answer. That's fine for a request to the camera itself, which answers in milliseconds; the timeout makes sure a stuck request can't stop the app for long.

### 3. JSON in and out

The requests are built with Jansson's `json_pack()`, which takes a template: `{s:s}` is an object with a string key and a string value, `i` is an integer, and `[...]` an array:

```c
json_pack("{s:s, s:s, s:{s:[{s:s, s:s}]}}", "apiVersion", "1.0", "method", "setPorts",
          "params", "ports", "port", id, "state", active ? app->on_state : app->off_state)
```

The API answers HTTP 200 even when it refuses a request: then the answer has an `error` with a message and a code, which the app logs. Otherwise it returns the answer's `data`.

### 4. Which state is active?

`state` in the API is the circuit, `open` or `closed`, not on or off. `find_output()` asks `getPorts` for the port's `normalState`: active is the other one. It also checks that the port is an output. The app never changes a port's direction or normal state: that depends on the wiring, and is yours to set on the web page.

The API counts ports from 0, as strings: `port_id()` turns the setting's 2 into `"1"`.

### 5. A pulse the camera runs

```c
json_pack("{s:s, s:s, s:{s:s, s:[{s:s, s:i}, {s:s, s:i}]}}", "apiVersion", "1.0",
          "method", "setStateSequence", "params", "port", id, "sequence",
          "state", flipped, "time", app->pulse_ms, "state", now, "time", 0)
```

Here `id` is the port as a string, `flipped` is the state that is not the current one, and `now` is the current one. `setStateSequence` takes a list of states, each with how long to keep it, in milliseconds. The last one, with time 0, stays. The camera runs it, so the pulse is exactly as long as asked, even if the app is busy. A new sequence while one still runs is refused: keep each pulse shorter than the time between pulses.

### 6. Settings without waiting

The camera calls `on_param_changed()` with the new value of each setting that changes. The app keeps that value in `app->settings`, a table of names and values:

```c
g_hash_table_replace(app->settings, g_strdup(dot ? dot + 1 : name),
                     g_strdup(value ? value : ""));
```

`apply_settings()` runs 300 ms later and takes the values from that table. It doesn't ask the camera for them with `ax_parameter_get()`: if the camera is just sending the app the next change, the camera waits for the app and the app for the camera, and both stand still for 20 seconds. The app only calls `ax_parameter_get()` at its start, in `watch_setting()`.

## Try it yourself

1. **Double blink.** Make each pulse two short flashes: a sequence of four states.
2. **Watch the output.** Subscribe to the output's own event, as in lesson 1: topic `tns1:Device/tnsaxis:IO/tnsaxis:OutputPort`, same `port` and `state`. Log its changes, and switch the output from the web page.
3. **Only by day.** Read the camera's time with `g_date_time_new_now_local()`, and pulse only between 8:00 and 18:00.
4. **A rule instead.** In **System -> Events -> Rules**, make a rule with the action **Toggle I/O while the rule is active** that turns the output on while your Switch from Foundations lesson 3 is on.

## Build it yourself

Would you rather write the code than read it? The `exercise` folder is this lesson's app with the important pieces taken out, and a `TODO` comment where each one was. Fill them in, with *How the code works* above as your guide, then build it. Install and start it the same way as above, with the package from the `exercise` folder:

```sh
cd ~/acap/Axis_ACAP_Tutorial_IO/lessons/02-drive-output/exercise
./build.sh
```

<!-- exercise-steps -->

1. `app/manifest.json`: After acapPackageConf, add resources.dbus.requiredMethods with the one D-Bus method the app may call: com.axis.HTTPConf1.VAPIXServiceAccounts1.GetCredentials.

   <details><summary>Hint</summary>

   resources sits next to acapPackageConf, at the top level. requiredMethods is a list of strings.

   </details>

2. `app/main.c`: Call GetCredentials with g_dbus_connection_call_sync(): service com.axis.HTTPConf1, object /com/axis/HTTPConf1/VAPIXServiceAccounts1, interface com.axis.HTTPConf1.VAPIXServiceAccounts1, with the account name VAPIX_ACCOUNT as a (s) tuple, and a (s) reply. Then delete the line under this TODO.

   <details><summary>Hint</summary>

   g_variant_new("(s)", VAPIX_ACCOUNT) makes the argument and G_VARIANT_TYPE("(s)") says what the reply holds. Use G_DBUS_CALL_FLAGS_NONE, -1 for the default timeout, NULL for no cancellable, and &error.

   </details>

3. `app/main.c`: Log in with the app's account: CURLOPT_USERPWD with app->credentials, and basic authentication, each checked like the options around them.

   <details><summary>Hint</summary>

   CURLOPT_HTTPAUTH takes a long: (long)CURLAUTH_BASIC. app->credentials is already "user:password", the form CURLOPT_USERPWD wants.

   </details>

4. `app/main.c`: The API answers 200 even when it refuses. When the reply has an "error", log the reply's method and the error's message and code, and return no data.

   <details><summary>Hint</summary>

   Read them with json_object_get(), then json_string_value() or json_integer_value(). It is one more else if, between "not JSON" and the else that takes "data".

   </details>

5. `app/main.c`: Active is the opposite of the port's normal state: set app->off_state to the normal state ("closed" or "open"), and app->on_state to the other one.

   <details><summary>Hint</summary>

   normal is the port's normalState from getPorts. Store string literals: the pointers must stay valid after data is freed.

   </details>

6. `app/main.c`: Build the setPorts request with json_pack(): apiVersion "1.0", method "setPorts", and params with ports, a list of one object: port id and state, on_state when active, else off_state.

   <details><summary>Hint</summary>

   getPorts in find_output() shows the outer part. In a json_pack() format, [...] is a list, and {s:s, s:s} an object with two strings.

   </details>

<!-- /exercise-steps -->

Stuck? Open a step's hint above, or run `./check.sh` in the `exercise` folder: it shows only the lines where your files differ from the lesson's. The finished code is in [`app/`](app/).

## Build it with AI

An AI assistant can explain this app, change it, and help when something breaks. [Foundations lesson 6](https://axis.mohome.net/Axis_ACAP_Tutorials/06-ai/) sets up VS Code with GitHub Copilot for these repositories and shows how to review what it does; the prompts work in other AI assistants too. Try the *Change it* exercise below yourself first, then with the assistant, and compare.

**Understand it.** In **Ask** mode:

```text
How does lessons/02-drive-output/app/main.c get permission to call VAPIX, and why does it read the port's normalState before it switches the output?
```

**Change it.** This is exercise 1 from *Try it yourself*. In **Agent** mode:

```text
In lessons/02-drive-output, make each pulse two short flashes instead of one: flipped for PulseMs, back for PulseMs, flipped for PulseMs, then back for good. Keep using setStateSequence. Then build the lesson with ./build.sh and fix any errors.
```

**Check its work** before you keep it:

- The sequence ends with the output's current state and time 0, so the camera leaves it there.
- The request is still built with `json_pack()`, not with `printf`.

**When it goes wrong**, paste the exact lines, not a description of them:

```text
The app logs "VAPIX refused setStateSequence". Here is the log:
<paste the log lines>
```

## If something goes wrong

<details>
<summary><code>Could not get a VAPIX account</code></summary>

If the message ends in `InvalidParameterValue: Invalid input parameter value`, the account name is refused: `VAPIX_ACCOUNT` may only have letters, digits and dashes, no underscore.

Otherwise, the Axis device has no VAPIX service accounts: they came with AXIS OS 11.9. Update its AXIS OS. The manifest must also list the D-Bus method, and have no `user` field: the accounts are only for apps that run as their own, dynamic user.

</details>

<details>
<summary><code>Port 2 is not an output</code> or <code>The camera has no I/O port 2</code></summary>

The port is an input, or the camera has no port 2. Set `OutputPort` to an output (`getPorts` above lists them), or, on a camera whose ports can be both, make it an output in **System -> Accessories -> I/O ports**. Then change a setting or restart the app: it checks the port when its settings change.

</details>

<details>
<summary><code>VAPIX request failed: Couldn't connect to server</code> or <code>Timeout was reached</code></summary>

The app can't reach `127.0.0.12`. If the camera uses a proxy (**System -> Network -> Global proxies**), add `127.0.0.12` to its **No proxy** list.

</details>

<details>
<summary>The log says <code>active</code>, but the lamp stays off</summary>

Check the wiring and the lamp's own power supply, and the port's state on the web page. If the lamp is on while the log says `inactive`, the port's **Normal state** is the wrong way round.

</details>

<details>
<summary><code>VAPIX refused setStateSequence</code></summary>

A pulse was asked for while the last one still ran. Make each pulse, `PulseMs`, shorter than the time between pulses, `PulseEverySeconds`.

</details>

## Axis's examples

Axis's own example code for the same thing, to compare with:

- [`vapix`](https://github.com/AxisCommunications/acap-native-sdk-examples/tree/main/vapix): a VAPIX service account from D-Bus, and a request with libcurl and Jansson.

The Axis guide to the service accounts is [VAPIX access for ACAP applications](https://developer.axis.com/acap/how-to-guides/VAPIX-access-for-ACAP-applications/).

## Next

The app can read an input and switch an output. In [lesson 3](../03-input-drives-output/README.md) it does both, with logic in between.
