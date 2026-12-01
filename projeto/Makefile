# Makefile do projeto -- daemon (so libc + pthreads) e interface GTK4
#
#   make                 compila os dois programas
#   make install         instala em ~/.local e a unit em ~/.config/systemd/user
#   make uninstall       desfaz o install
#   make clean           apaga o que foi compilado

CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -O2 -g
PREFIX  ?= $(HOME)/.local
BINDIR  := $(PREFIX)/bin
UNITDIR ?= $(HOME)/.config/systemd/user

# TODO: troque "projeto" pelo nome do seu sistema (e renomeie a unit)
DAEMON  := daemon/projetod
GUI     := gui/projeto-gui
UNIT    := systemd/projetod.service

GTK_CFLAGS := $(shell pkg-config --cflags gtk4)
GTK_LIBS   := $(shell pkg-config --libs gtk4)

all: $(DAEMON) $(GUI)

$(DAEMON): daemon/main.c comum/protocolo.h
	$(CC) $(CFLAGS) -o $@ daemon/main.c -pthread

$(GUI): gui/main.c comum/protocolo.h
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -o $@ gui/main.c $(GTK_LIBS)

install: all
	install -D -m 755 $(DAEMON) $(BINDIR)/projetod
	install -D -m 755 $(GUI) $(BINDIR)/projeto-gui
	mkdir -p $(UNITDIR)
	sed 's|@BINDIR@|$(BINDIR)|' $(UNIT).in > $(UNITDIR)/projetod.service
	@echo "Agora, num terminal FORA do toolbox:"
	@echo "  systemctl --user daemon-reload && systemctl --user start projetod"

uninstall:
	rm -f $(BINDIR)/projetod $(BINDIR)/projeto-gui $(UNITDIR)/projetod.service

clean:
	rm -f $(DAEMON) $(GUI)

.PHONY: all install uninstall clean
