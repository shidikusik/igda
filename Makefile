# Nebula OS — сборка и установка рабочей среды Nebula и её приложений.
#
#   make            — собрать nebula-wm
#   make install    — установить в $(DESTDIR)$(PREFIX) (по умолчанию /usr)
#   make uninstall  — удалить установленное
#   make clean      — удалить артефакты сборки

PREFIX  ?= /usr
DESTDIR ?=
CC      ?= gcc
CFLAGS  ?= -O2 -Wall
LDLIBS   = -lX11

BINDIR   = $(DESTDIR)$(PREFIX)/bin
DATADIR  = $(DESTDIR)$(PREFIX)/share

WM_BIN   = de/wm/nebula-wm
DE_BINS  = de/bin/nebula-session de/bin/nebula-panel \
           de/bin/nebula-launcher de/bin/nebula-settings
APP_BINS = apps/bin/nebula-files apps/bin/nebula-edit apps/bin/nebula-term \
           apps/bin/nebula-calc apps/bin/nebula-image

all: $(WM_BIN)

$(WM_BIN): de/wm/nebula-wm.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

install: all
	install -d $(BINDIR)
	install -m755 $(WM_BIN) $(DE_BINS) $(APP_BINS) $(BINDIR)/
	install -d $(DATADIR)/xsessions
	install -m644 de/data/xsessions/nebula.desktop $(DATADIR)/xsessions/
	install -d $(DATADIR)/applications
	install -m644 de/data/applications/*.desktop $(DATADIR)/applications/
	install -d $(DATADIR)/nebula/wallpapers
	install -m644 de/data/wallpapers/*.png $(DATADIR)/nebula/wallpapers/

uninstall:
	rm -f $(BINDIR)/nebula-wm $(BINDIR)/nebula-session \
	      $(BINDIR)/nebula-panel $(BINDIR)/nebula-launcher \
	      $(BINDIR)/nebula-settings $(BINDIR)/nebula-files \
	      $(BINDIR)/nebula-edit $(BINDIR)/nebula-term \
	      $(BINDIR)/nebula-calc $(BINDIR)/nebula-image
	rm -f $(DATADIR)/xsessions/nebula.desktop
	rm -f $(DATADIR)/applications/nebula-*.desktop
	rm -rf $(DATADIR)/nebula

clean:
	rm -f $(WM_BIN)

.PHONY: all install uninstall clean
