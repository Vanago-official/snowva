PREFIX ?= $(HOME)/.local
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra
PKGS = ncursesw fftw3 libpulse-simple
CFLAGS += $(shell pkg-config --cflags $(PKGS)) -Ibuild
LDLIBS = $(shell pkg-config --libs $(PKGS)) -lpthread -lm

SRC = src/snowva.c src/config.c src/core.c src/input.c src/snow.c src/settings.c
OBJ = $(SRC:src/%.c=build/%.o)

snowva: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ) $(LDLIBS)

build/default_config.h: example_files/config
	@mkdir -p build
	@echo 'static const char default_config[] =' > $@
	@sed -e 's/\\/\\\\/g' -e 's/"/\\"/g' -e 's/^/"/' -e 's/$$/\\n"/' $< >> $@
	@echo ';' >> $@

build/config.o: build/default_config.h

build/%.o: src/%.c src/*.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c -o $@ $<

install: snowva
	install -Dm755 snowva $(DESTDIR)$(PREFIX)/bin/snowva
	install -Dm644 example_files/config $(DESTDIR)$(PREFIX)/share/doc/snowva/config

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/snowva
	rm -rf $(DESTDIR)$(PREFIX)/share/doc/snowva

clean:
	rm -rf build snowva

.PHONY: install uninstall clean
