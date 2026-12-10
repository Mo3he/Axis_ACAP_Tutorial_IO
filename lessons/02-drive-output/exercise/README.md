# Exercise: 02-drive-output

This is the lesson's app with 6 pieces taken out. Fill in each TODO, then build and install it as in the lesson. The [lesson](../README.md#build-it-yourself) explains each step; the finished code is in [../app](../app).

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


To compare your files with the lesson's, run `./check.sh` in this folder. It shows only the lines that differ.

This folder is generated from the lesson by `tools/exercises.mjs`; change the lesson and `exercise.json`, not these files.
