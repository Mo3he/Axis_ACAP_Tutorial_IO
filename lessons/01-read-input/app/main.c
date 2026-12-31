// IO 1: read a digital input. The camera sends an event whenever one of its
// input ports changes; this app subscribes to that event and logs the input
// in its InputPort setting:
//
//   Input 1: active
//   Input 1: inactive
//
// The event is the one the camera calls "Digital input port" (in the rule
// editor: I/O -> Digital input is active):
//
//   topic   tns1:Device / tnsaxis:IO / tnsaxis:Port
//   port    which input, counted from 0: the web interface's Input 1 is port 0
//   state   TRUE while the input is active, FALSE while it is inactive
//
// It is stateful, so the camera knows the state of every input at any time.

#include <axsdk/axevent.h>
#include <axsdk/axparameter.h>
#include <glib-unix.h>
#include <glib.h>
#include <stdlib.h>
#include <syslog.h>

#define APP_NAME "io_input"
#define MAX_PORTS 64

typedef struct {
    AXParameter* params;
    AXEventHandler* events;
    guint subscription;
    int new_input;           // the setting: its newest value
    int input;               // the input to log, numbered from 1 as on the web page; 0 = none yet
    int states[MAX_PORTS];   // last state of each port: -1 unknown, 0 inactive, 1 active
    gint apply_pending;
} App;

// --- The input event ---------------------------------------------------------

static void log_input(App* app) {
    int state = app->states[app->input - 1];
    if (state < 0) {
        syslog(LOG_INFO, "Input %d: no state yet; it shows when the input changes", app->input);
    } else {
        syslog(LOG_INFO, "Input %d: %s", app->input, state ? "active" : "inactive");
    }
}

// axevent calls this for every input port event, on the main loop. It keeps
// the state of every port, so a new InputPort setting can show its state at once.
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
    } else if (port >= 0 && port < MAX_PORTS) {
        app->states[port] = active ? 1 : 0;
        // The event counts from 0, people count from 1.
        if (port == app->input - 1) {
            log_input(app);
        }
    }
    ax_event_free(event);
}

// Subscribe to the input event of every port: the callback picks the one in
// the setting, so changing the setting needs no new subscription.
static gboolean subscribe(App* app) {
    GError* error           = NULL;
    AXEventKeyValueSet* set = ax_event_key_value_set_new();
    // A key with a NULL value matches any value: every port, either state.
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

static gboolean apply_settings(gpointer user_data) {
    App* app = user_data;
    g_atomic_int_set(&app->apply_pending, 0);
    int input = CLAMP(app->new_input, 1, MAX_PORTS);
    if (input == app->input) {
        return G_SOURCE_REMOVE;
    }
    app->input = input;
    syslog(LOG_INFO, "Settings: InputPort=%d", input);
    log_input(app);
    return G_SOURCE_REMOVE;
}

// Runs inside axparameter: only keep the value and schedule the work, for a moment later, once
// the camera has reported every changed setting (Foundations 2).
static void on_param_changed(const gchar* name, const gchar* value, gpointer user_data) {
    (void)name;  // there is only one setting
    App* app       = user_data;
    app->new_input = atoi(value ? value : "");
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
    for (int i = 0; i < MAX_PORTS; i++) {
        app.states[i] = -1;
    }

    app.params = ax_parameter_new(APP_NAME, &error);
    if (!app.params) {
        syslog(LOG_ERR, "Could not open parameters: %s", error->message);
        return EXIT_FAILURE;
    }
    if (!ax_parameter_register_callback(app.params, "InputPort", on_param_changed, &app, &error)) {
        syslog(LOG_ERR, "Could not watch InputPort: %s", error->message);
        return EXIT_FAILURE;
    }
    // Read the setting once, here. From now on the camera sends the changes. Asking
    // again later can go wrong: if the camera is just sending a change, the app and
    // the camera wait for each other for 20 seconds.
    g_autofree gchar* first = NULL;
    app.new_input           = 1;
    if (ax_parameter_get(app.params, "InputPort", &first, NULL)) {
        app.new_input = atoi(first);
    }
    app.events = ax_event_handler_new();
    if (!subscribe(&app)) {
        return EXIT_FAILURE;
    }

    // The input event is stateful, so the camera can tell a new subscriber the
    // current state of every input. Give it a moment, then apply the setting
    // and log the input's state.
    g_timeout_add_seconds(2, apply_settings, &app);

    GMainLoop* loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, on_signal, loop);
    g_unix_signal_add(SIGINT, on_signal, loop);
    g_main_loop_run(loop);

    // The event handler and its subscription are not cleaned up here: with the
    // main loop stopped, those calls can wait 2 seconds in vain. The camera
    // removes them when the app is gone.
    ax_parameter_free(app.params);
    g_main_loop_unref(loop);
    syslog(LOG_INFO, "Stopped");
    return EXIT_SUCCESS;
}
