PROG = io_output
SRCS = main.c
PKGS = axparameter gio-2.0 glib-2.0 jansson libcurl

# No -Werror here, so it builds while TODOs are still open.
CFLAGS += -Wall -Wextra $(shell pkg-config --cflags $(PKGS))
LDLIBS += $(shell pkg-config --libs $(PKGS))

all: $(PROG)

$(PROG): $(SRCS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(PROG) *.eap *LICENSE.txt
