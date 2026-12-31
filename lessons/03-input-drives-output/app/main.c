// IO 3: an input switches an output, the classic "door contact turns on the
// light". Lesson 1's input event, lesson 2's output, and a little logic between.
//
// Settings:
//   InputPort    the input to watch, numbered from 1 as on the web page
//   OutputPort   the output to switch
//   Mode         follow   the output is active while the input is
//                invert   the output is active while the input isn't
//                pulse    each time the input becomes active, the output is
//                         active for PulseMs, then the camera switches it back
//   PulseMs      how long a pulse lasts

#include <axsdk/axevent.h>
#include <axsdk/axparameter.h>
#include <curl/curl.h>
#include <gio/gio.h>
#include <glib-unix.h>
#include <glib.h>
#include <jansson.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define APP_NAME "io_link"
// The name of the app's VAPIX account. The camera only accepts letters,
// digits and dashes here, so it can't be the appName with its underscore.
#define VAPIX_ACCOUNT "io-link"
#define PORT_API "http://127.0.0.12/axis-cgi/io/portmanagement.cgi"

typedef enum { MODE_FOLLOW, MODE_INVERT, MODE_PULSE } Mode;
static const char* MODE_NAMES[] = {"follow", "invert", "pulse"};

typedef struct {
    AXParameter* params;
    GHashTable* settings;  // the settings: name -> newest value
    AXEventHandler* events;
    guint subscription;
    CURL* curl;
    struct curl_slist* headers;
    gchar* credentials;      // "user:password", kept in memory only
    int input;               // numbered from 1; 0 = not read yet
    int output;
    Mode mode;
    int pulse_ms;
    int input_state;         // -1 unknown, 0 inactive, 1 active
    gboolean usable;         // the output port exists and is an output
    const char* on_state;    // the output's circuit state ("open" or "closed") that is active
    const char* off_state;   // the output's normal state
    gint apply_pending;
} App;

// --- VAPIX from inside the app (lesson 2) ----------------------------------------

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

static size_t on_data(char* data, size_t size, size_t count, void* answer) {
    g_string_append_len(answer, data, size * count);
    return size * count;
}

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

// --- The ports ------------------------------------------------------------------

// The API numbers ports from 0: the web page's port 2 is "1".
static gchar* port_id(int port) {
    return g_strdup_printf("%d", port - 1);
}

// One getPorts request tells both what the output is, as in lesson 2, and
// the input's state right now: active when it isn't in its normal state.
static void read_ports(App* app) {
    app->usable      = FALSE;
    app->input_state = -1;
    json_t* data = port_api(app, json_pack("{s:s, s:s}", "apiVersion", "1.0", "method", "getPorts"));
    if (!data) {
        return;
    }
    g_autofree gchar* input_id  = port_id(app->input);
    g_autofree gchar* output_id = port_id(app->output);
    size_t i;
    json_t* item;
    json_array_foreach(json_object_get(data, "items"), i, item) {
        const char* id        = json_string_value(json_object_get(item, "port"));
        const char* direction = json_string_value(json_object_get(item, "direction"));
        const char* state     = json_string_value(json_object_get(item, "state"));
        const char* normal    = json_string_value(json_object_get(item, "normalState"));
        if (g_strcmp0(id, input_id) == 0 && g_strcmp0(direction, "input") == 0 && state &&
            normal) {
            app->input_state = g_strcmp0(state, normal) != 0;
        }
        if (g_strcmp0(id, output_id) == 0 && g_strcmp0(direction, "output") == 0) {
            gboolean normal_closed = g_strcmp0(normal, "closed") == 0;
            app->off_state         = normal_closed ? "closed" : "open";
            app->on_state          = normal_closed ? "open" : "closed";
            app->usable            = TRUE;
        }
    }
    json_decref(data);
    if (app->input_state < 0) {
        syslog(LOG_ERR, "Port %d is not an input", app->input);
    }
    if (!app->usable) {
        syslog(LOG_ERR, "Port %d is not an output", app->output);
    }
}

static gboolean set_output(App* app, gboolean active) {
    g_autofree gchar* id = port_id(app->output);
    json_t* data         = port_api(
        app, json_pack("{s:s, s:s, s:{s:[{s:s, s:s}]}}", "apiVersion", "1.0", "method", "setPorts",
                               "params", "ports", "port", id, "state",
                               active ? app->on_state : app->off_state));
    json_decref(data);
    return data != NULL;
}

// Active for PulseMs, then back to the normal state, run by the camera.
static gboolean pulse_output(App* app) {
    g_autofree gchar* id = port_id(app->output);
    json_t* data         = port_api(
        app, json_pack("{s:s, s:s, s:{s:s, s:[{s:s, s:i}, {s:s, s:i}]}}", "apiVersion", "1.0",
                               "method", "setStateSequence", "params", "port", id, "sequence",
                               "state", app->on_state, "time", app->pulse_ms, "state",
                               app->off_state, "time", 0));
    json_decref(data);
    return data != NULL;
}

// --- The logic --------------------------------------------------------------------

// What the output does when the input changes. `changed` is FALSE when the
// app only puts the output in step with the input, at the start or after a
// setting changed: that is no activation, so it never starts a pulse.
static void react(App* app, gboolean changed) {
    gboolean active   = app->input_state == 1;
    const char* input = active ? "active" : "inactive";
    if (!app->usable || app->input_state < 0) {
        return;
    }
    switch (app->mode) {
    case MODE_FOLLOW:
    case MODE_INVERT: {
        gboolean on = app->mode == MODE_FOLLOW ? active : !active;
        if (set_output(app, on)) {
            syslog(LOG_INFO, "Input %d: %s -> output %d: %s", app->input, input, app->output,
                   on ? "active" : "inactive");
        }
        break;
    }
    case MODE_PULSE:
        if (changed && active) {
            if (pulse_output(app)) {
                syslog(LOG_INFO, "Input %d: active -> output %d: pulse of %d ms", app->input,
                       app->output, app->pulse_ms);
            }
        } else {
            syslog(LOG_INFO, "Input %d: %s", app->input, input);
            if (!changed && set_output(app, FALSE)) {
                syslog(LOG_INFO, "Output %d: inactive", app->output);
            }
        }
        break;
    }
}

// axevent calls this for every input port event, on the main loop (lesson 1).
static void on_input_event(guint subscription, AXEvent* event, gpointer user_data) {
    (void)subscription;
    App* app                      = user_data;
    const AXEventKeyValueSet* set = ax_event_get_key_value_set(event);
    gint port                     = -1;
    gboolean active               = FALSE;
    GError* error                 = NULL;
    if (!ax_event_key_value_set_get_integer(set, "port", NULL, &port, &error) ||
        !ax_event_key_value_set_get_boolean(set, "state", NULL, &active, &error)) {
        syslog(LOG_WARNING, "Unexpected input event: %s", error->message);
        g_error_free(error);
    } else if (port == app->input - 1 && (active ? 1 : 0) != app->input_state) {
        // Only real changes: the app may already know this state from getPorts.
        app->input_state = active ? 1 : 0;
        react(app, TRUE);
    }
    ax_event_free(event);
}

static gboolean subscribe(App* app) {
    GError* error           = NULL;
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    gboolean ok =
        ax_event_key_value_set_add_key_value(set, "topic0", "tns1", "Device", AX_VALUE_TYPE_STRING,
                                             &error) &&
        ax_event_key_value_set_add_key_value(set, "topic1", "tnsaxis", "IO", AX_VALUE_TYPE_STRING,
                                             &error) &&
        ax_event_key_value_set_add_key_value(set, "topic2", "tnsaxis", "Port",
                                             AX_VALUE_TYPE_STRING, &error) &&
        ax_event_key_value_set_add_key_value(set, "port", NULL, NULL, AX_VALUE_TYPE_INT, &error) &&
        ax_event_key_value_set_add_key_value(set, "state", NULL, NULL, AX_VALUE_TYPE_BOOL,
                                             &error) &&
        ax_event_handler_subscribe(app->events, set, &app->subscription, on_input_event, app,
                                   &error);
    ax_event_key_value_set_free(set);
    if (!ok) {
        syslog(LOG_ERR, "Could not subscribe to the input events: %s", error->message);
        g_error_free(error);
    }
    return ok;
}

// --- Settings (Foundations 2) -------------------------------------------------

// Asks the camera for a setting. Only at the start (lesson 2).
static gchar* get_param(App* app, const char* name) {
    gchar* value = NULL;
    if (!ax_parameter_get(app->params, name, &value, NULL)) {
        return g_strdup("");
    }
    return value;
}

// The newest value of a setting, as the camera sent it.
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
    const gchar* mode_text = get_setting(app, "Mode");
    int input              = CLAMP(get_int(app, "InputPort"), 1, 64);
    int output             = CLAMP(get_int(app, "OutputPort"), 1, 64);
    int pulse_ms           = CLAMP(get_int(app, "PulseMs"), 100, 60000);
    Mode mode              = MODE_FOLLOW;
    for (Mode m = MODE_FOLLOW; m <= MODE_PULSE; m++) {
        if (g_strcmp0(mode_text, MODE_NAMES[m]) == 0) {
            mode = m;
        }
    }
    if (input == app->input && output == app->output && mode == app->mode &&
        pulse_ms == app->pulse_ms) {
        return G_SOURCE_REMOVE;
    }
    // A different output: switch the old one off first.
    if (app->usable && output != app->output) {
        set_output(app, FALSE);
    }
    app->input    = input;
    app->output   = output;
    app->mode     = mode;
    app->pulse_ms = pulse_ms;
    syslog(LOG_INFO, "Settings: InputPort=%d OutputPort=%d Mode=%s PulseMs=%d", input, output,
           MODE_NAMES[mode], pulse_ms);
    read_ports(app);
    react(app, FALSE);
    return G_SOURCE_REMOVE;
}

// Runs inside axparameter: only keep the value and schedule the work, for a moment later, once
// the camera has reported every changed setting (Foundations 2).
static void on_param_changed(const gchar* name, const gchar* value, gpointer user_data) {
    App* app = user_data;
    // Keep the new value (lesson 2). The name comes as root.<app>.<setting>.
    const char* dot = strrchr(name, '.');
    g_hash_table_replace(app->settings, g_strdup(dot ? dot + 1 : name),
                         g_strdup(value ? value : ""));
    if (g_atomic_int_compare_and_exchange(&app->apply_pending, 0, 1)) {
        g_timeout_add(300, apply_settings, app);
    }
}

static gboolean on_signal(gpointer loop) {
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

int main(void) {
    openlog(APP_NAME, LOG_PID, LOG_USER);
    App app       = {0};
    GError* error = NULL;
    app.input_state = -1;

    app.params = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }
    app.settings           = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    const char* settings[] = {"InputPort", "OutputPort", "Mode", "PulseMs"};
    for (size_t i = 0; i < G_N_ELEMENTS(settings); i++) {
        if (!ax_parameter_register_callback(app.params, settings[i], on_param_changed, &app,
                                            &error)) {
            syslog(LOG_ERR, "Could not watch %s: %s", settings[i], error->message);
            return EXIT_FAILURE;
        }
        g_hash_table_replace(app.settings, g_strdup(settings[i]), get_param(&app, settings[i]));
    }

    app.credentials = get_vapix_credentials();
    if (!app.credentials || curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK ||
        !setup_curl(&app)) {
        return EXIT_FAILURE;
    }
    syslog(LOG_INFO, "Got a VAPIX account from the camera");
    app.events = ax_event_handler_new();
    if (!subscribe(&app)) {
        return EXIT_FAILURE;
    }
    // Read the settings and ports, and put the output in step with the input.
    apply_settings(&app);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_unix_signal_add(SIGINT, on_signal, loop);
    g_main_loop_run(loop);

    // Leave nothing switched on when the app stops.
    if (app.usable) {
        set_output(&app, FALSE);
    }
    // The event handler and its subscription are not cleaned up here: with the
    // main loop stopped, those calls can wait 2 seconds in vain. The camera
    // removes them when the app is gone.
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
