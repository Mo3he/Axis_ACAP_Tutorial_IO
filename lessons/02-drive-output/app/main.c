// IO 2: switch an output port, such as a relay, from the app.
//
// An app has no direct access to the I/O ports. It asks the camera, like any
// other program would, with VAPIX, the camera's HTTP API:
//
//   1. The camera gives the app its own VAPIX account over D-Bus.
//   2. The app sends JSON requests to the I/O port management API,
//      io/portmanagement.cgi, on 127.0.0.12, an address only apps can reach.
//
// Settings:
//   OutputPort          the output to switch, numbered from 1 as on the web page
//   Active              yes = the output is active (a relay pulls in)
//   PulseEverySeconds   0 = off; else flip the output for PulseMs that often,
//                       and let the camera switch it back (setStateSequence)
//   PulseMs             how long one pulse lasts

#include <axsdk/axparameter.h>
#include <curl/curl.h>
#include <gio/gio.h>
#include <glib-unix.h>
#include <glib.h>
#include <jansson.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define APP_NAME "io_output"
// The name of the app's VAPIX account. The camera only accepts letters,
// digits and dashes here, so it can't be the appName with its underscore.
#define VAPIX_ACCOUNT "io-output"
#define PORT_API "http://127.0.0.12/axis-cgi/io/portmanagement.cgi"

typedef struct {
    AXParameter* params;
    GHashTable* settings;  // the settings: name -> newest value
    CURL* curl;
    struct curl_slist* headers;
    gchar* credentials;      // "user:password", kept in memory only
    int output;              // numbered from 1; 0 = not read yet
    gboolean active;
    int pulse_every;
    int pulse_ms;
    gboolean usable;         // the port exists and is an output
    const char* on_state;    // the circuit state ("open" or "closed") that is active
    const char* off_state;   // the port's normal state
    guint pulse_timer;
    gint apply_pending;
} App;

// --- VAPIX from inside the app --------------------------------------------------

// Asks the camera for a VAPIX account for this app. The manifest allows this
// one D-Bus method (resources.dbus.requiredMethods). The answer is
// "user:password", which is what libcurl wants.
static gchar* get_vapix_credentials(void) {
    GError* error        = NULL;
    GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, &error);
    if (!bus) {
        syslog(LOG_ERR, "Could not connect to D-Bus: %s", error->message);
        g_error_free(error);
        return NULL;
    }
    GVariant* result = g_dbus_connection_call_sync(
        bus, "com.axis.HTTPConf1", "/com/axis/HTTPConf1/VAPIXServiceAccounts1",
        "com.axis.HTTPConf1.VAPIXServiceAccounts1", "GetCredentials",
        g_variant_new("(s)", VAPIX_ACCOUNT), G_VARIANT_TYPE("(s)"), G_DBUS_CALL_FLAGS_NONE, -1, NULL,
        &error);
    g_object_unref(bus);
    if (!result) {
        // Fatal: the app exits, and the camera restarts it (runMode respawn).
        syslog(LOG_ERR, "Could not get a VAPIX account '%s': %s", VAPIX_ACCOUNT, error->message);
        g_error_free(error);
        return NULL;
    }
    gchar* credentials = NULL;
    g_variant_get(result, "(s)", &credentials);
    g_variant_unref(result);
    return credentials;
}

// libcurl hands over the answer in pieces; collect them in a GString.
static size_t on_data(char* data, size_t size, size_t count, void* answer) {
    g_string_append_len(answer, data, size * count);
    return size * count;
}

// The options that are the same for every request.
static gboolean setup_curl(App* app) {
    app->headers = curl_slist_append(NULL, "Content-Type: application/json");
    app->curl    = curl_easy_init();
    if (!app->headers || !app->curl ||
        curl_easy_setopt(app->curl, CURLOPT_URL, PORT_API) != CURLE_OK ||
        curl_easy_setopt(app->curl, CURLOPT_USERPWD, app->credentials) != CURLE_OK ||
        curl_easy_setopt(app->curl, CURLOPT_HTTPAUTH, (long)CURLAUTH_BASIC) != CURLE_OK ||
        curl_easy_setopt(app->curl, CURLOPT_HTTPHEADER, app->headers) != CURLE_OK ||
        curl_easy_setopt(app->curl, CURLOPT_WRITEFUNCTION, on_data) != CURLE_OK ||
        // Never wait long: the request runs on the main loop.
        curl_easy_setopt(app->curl, CURLOPT_TIMEOUT_MS, 5000L) != CURLE_OK) {
        syslog(LOG_ERR, "Could not set up libcurl");
        return FALSE;
    }
    return TRUE;
}

// Sends one request to the port management API, and returns the "data" of
// its answer (free it with json_decref), or NULL after logging why not.
// Takes over the request.
static json_t* port_api(App* app, json_t* request) {
    char* body = request ? json_dumps(request, JSON_COMPACT) : NULL;
    json_decref(request);
    if (!body) {
        syslog(LOG_ERR, "Could not build the request");
        return NULL;
    }
    GString* answer = g_string_new(NULL);
    json_t* data    = NULL;
    long status     = 0;
    CURLcode res    = curl_easy_setopt(app->curl, CURLOPT_POSTFIELDS, body);
    if (res == CURLE_OK) {
        res = curl_easy_setopt(app->curl, CURLOPT_WRITEDATA, answer);
    }
    if (res == CURLE_OK) {
        res = curl_easy_perform(app->curl);
    }
    if (res == CURLE_OK) {
        res = curl_easy_getinfo(app->curl, CURLINFO_RESPONSE_CODE, &status);
    }

    if (res != CURLE_OK) {
        syslog(LOG_ERR, "VAPIX request failed: %s", curl_easy_strerror(res));
    } else if (status != 200) {
        syslog(LOG_ERR, "VAPIX answered HTTP %ld: %s", status, answer->str);
    } else {
        // The API answers 200 even when it refuses: then there is an "error".
        json_error_t parse_error;
        json_t* reply = json_loads(answer->str, 0, &parse_error);
        json_t* error = json_object_get(reply, "error");
        if (!reply) {
            syslog(LOG_ERR, "VAPIX answer is not JSON: %s", parse_error.text);
        } else if (error) {
            syslog(LOG_ERR, "VAPIX refused %s: %s (code %d)",
                   json_string_value(json_object_get(reply, "method")),
                   json_string_value(json_object_get(error, "message")),
                   (int)json_integer_value(json_object_get(error, "code")));
        } else {
            data = json_incref(json_object_get(reply, "data"));
        }
        json_decref(reply);
    }
    g_string_free(answer, TRUE);
    free(body);
    return data;
}

// --- The output port ------------------------------------------------------------

// The API numbers ports from 0: the web page's port 2 is "1".
static gchar* port_id(int port) {
    return g_strdup_printf("%d", port - 1);
}

// Looks the port up with getPorts: is it an output, and what is its normal
// state? Active is the other circuit state: "closed" when normal is "open".
static gboolean find_output(App* app) {
    json_t* data = port_api(app, json_pack("{s:s, s:s}", "apiVersion", "1.0", "method", "getPorts"));
    if (!data) {
        return FALSE;
    }
    g_autofree gchar* id = port_id(app->output);
    gboolean usable      = FALSE;
    gboolean found       = FALSE;
    size_t i;
    json_t* item;
    json_array_foreach(json_object_get(data, "items"), i, item) {
        if (g_strcmp0(json_string_value(json_object_get(item, "port")), id) != 0) {
            continue;
        }
        found                 = TRUE;
        const char* direction = json_string_value(json_object_get(item, "direction"));
        const char* normal    = json_string_value(json_object_get(item, "normalState"));
        if (g_strcmp0(direction, "output") != 0) {
            syslog(LOG_ERR, "Port %d is not an output (direction: %s)", app->output,
                   direction ? direction : "unknown");
        } else {
            gboolean normal_closed = g_strcmp0(normal, "closed") == 0;
            app->off_state         = normal_closed ? "closed" : "open";
            app->on_state          = normal_closed ? "open" : "closed";
            usable                 = TRUE;
        }
    }
    if (!found) {
        syslog(LOG_ERR, "The camera has no I/O port %d", app->output);
    }
    json_decref(data);
    return usable;
}

// setPorts with a new state for the port.
static void set_output(App* app, gboolean active) {
    g_autofree gchar* id = port_id(app->output);
    json_t* data         = port_api(
        app, json_pack("{s:s, s:s, s:{s:[{s:s, s:s}]}}", "apiVersion", "1.0", "method", "setPorts",
                               "params", "ports", "port", id, "state",
                               active ? app->on_state : app->off_state));
    if (data) {
        syslog(LOG_INFO, "Output %d: %s", app->output, active ? "active" : "inactive");
        json_decref(data);
    }
}

// setStateSequence: flip the output for PulseMs, then back. The camera runs
// the sequence itself, so the app doesn't have to switch it back on time.
static gboolean on_pulse(gpointer user_data) {
    App* app             = user_data;
    const char* now      = app->active ? app->on_state : app->off_state;
    const char* flipped  = app->active ? app->off_state : app->on_state;
    g_autofree gchar* id = port_id(app->output);
    json_t* data         = port_api(
        app, json_pack("{s:s, s:s, s:{s:s, s:[{s:s, s:i}, {s:s, s:i}]}}", "apiVersion", "1.0",
                               "method", "setStateSequence", "params", "port", id, "sequence",
                               "state", flipped, "time", app->pulse_ms, "state", now, "time", 0));
    if (data) {
        syslog(LOG_INFO, "Output %d: pulse of %d ms", app->output, app->pulse_ms);
        json_decref(data);
    }
    return G_SOURCE_CONTINUE;
}

// --- Settings (Foundations 2) -------------------------------------------------

static const gchar* get_setting(App* app, const char* name) {
    const gchar* value = g_hash_table_lookup(app->settings, name);
    return value ? value : "";
}

static int get_int(App* app, const char* name) {
    return atoi(get_setting(app, name));
}

static gboolean apply_settings(gpointer user_data) {
    App* app = user_data;
    g_atomic_int_set(&app->apply_pending, 0);
    int output      = CLAMP(get_int(app, "OutputPort"), 1, 64);
    gboolean active = g_strcmp0(get_setting(app, "Active"), "yes") == 0;
    int pulse_every = CLAMP(get_int(app, "PulseEverySeconds"), 0, 3600);
    int pulse_ms    = CLAMP(get_int(app, "PulseMs"), 100, 60000);
    if (output == app->output && active == app->active && pulse_every == app->pulse_every &&
        pulse_ms == app->pulse_ms) {
        return G_SOURCE_REMOVE;
    }
    // A different port: switch the old one off first.
    if (app->usable && output != app->output) {
        set_output(app, FALSE);
    }
    app->output      = output;
    app->active      = active;
    app->pulse_every = pulse_every;
    app->pulse_ms    = pulse_ms;
    syslog(LOG_INFO, "Settings: OutputPort=%d Active=%s PulseEverySeconds=%d PulseMs=%d", output,
           active ? "yes" : "no", pulse_every, pulse_ms);

    app->usable = find_output(app);
    if (app->usable) {
        set_output(app, active);
    }
    if (app->pulse_timer) {
        g_source_remove(app->pulse_timer);
        app->pulse_timer = 0;
    }
    if (app->usable && pulse_every > 0) {
        app->pulse_timer = g_timeout_add_seconds(pulse_every, on_pulse, app);
    }
    return G_SOURCE_REMOVE;
}

// The camera calls this with the new value of a setting. Keep the value: asking
// for it later with ax_parameter_get() can go wrong. If the camera is just
// sending the next change, it waits for the app while the app waits for the
// camera, for 20 seconds. The work itself comes a moment later, once for all
// settings that change together (Foundations 2).
static void on_param_changed(const gchar* name, const gchar* value, gpointer user_data) {
    App* app = user_data;
    // The name comes as root.<app>.<setting>.
    const char* dot = strrchr(name, '.');
    g_hash_table_replace(app->settings, g_strdup(dot ? dot + 1 : name),
                         g_strdup(value ? value : ""));
    if (g_atomic_int_compare_and_exchange(&app->apply_pending, 0, 1)) {
        g_timeout_add(300, apply_settings, app);
    }
}

// Reads a setting once, at the start. From then on the camera reports changes.
static gboolean watch_setting(App* app, const char* name) {
    GError* error = NULL;
    gchar* value  = NULL;
    if (!ax_parameter_register_callback(app->params, name, on_param_changed, app, &error) ||
        !ax_parameter_get(app->params, name, &value, &error)) {
        syslog(LOG_ERR, "Could not watch %s: %s", name, error->message);
        g_error_free(error);
        return FALSE;
    }
    g_hash_table_replace(app->settings, g_strdup(name), value);
    return TRUE;
}

static gboolean on_signal(gpointer loop) {
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    App app       = {0};
    GError* error = NULL;

    app.params = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }
    app.settings           = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    const char* settings[] = {"OutputPort", "Active", "PulseEverySeconds", "PulseMs"};
    for (size_t i = 0; i < G_N_ELEMENTS(settings); i++) {
        if (!watch_setting(&app, settings[i])) {
            return EXIT_FAILURE;
        }
    }

    app.credentials = get_vapix_credentials();
    if (!app.credentials || curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK ||
        !setup_curl(&app)) {
        return EXIT_FAILURE;
    }
    syslog(LOG_INFO, "Got a VAPIX account from the camera");
    apply_settings(&app);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_unix_signal_add(SIGINT, on_signal, loop);
    g_main_loop_run(loop);

    // Leave nothing switched on when the app stops.
    if (app.usable) {
        set_output(&app, FALSE);
    }
    curl_easy_cleanup(app.curl);
    curl_slist_free_all(app.headers);
    curl_global_cleanup();
    g_free(app.credentials);
    ax_parameter_free(app.params);
    g_hash_table_unref(app.settings);
    g_main_loop_unref(loop);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
