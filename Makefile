CC = gcc
CFLAGS = -Wall -Wextra -O2 -g
OPT_NATIVE ?= 0
OPT_LTO ?= 0
ifeq ($(OPT_NATIVE),1)
CFLAGS += -march=native
endif
ifeq ($(OPT_LTO),1)
CFLAGS += -flto
endif
POD2MAN = pod2man
POD2MARKDOWN = pod2markdown
VERSION = 0.2.2
PREFIX ?= /usr/local
DESTDIR ?=
DISTDIR = minidrom-$(VERSION)
TARBALL = $(DISTDIR).tar.gz

.PHONY: all docs test clean install uninstall dist checksum

all: minidrom

test: minidrom
	./tests/run_tests.sh

minidrom: minidrom.o
	$(CC) $(CFLAGS) -o minidrom minidrom.o

minidrom.o: minidrom.c minidrom.h
	$(CC) $(CFLAGS) -c minidrom.c

docs: README.md man/man1/minidrom.1

README.md: doc/minidrom.pod
	$(POD2MARKDOWN) doc/minidrom.pod README.md

man/man1/minidrom.1: doc/minidrom.pod
	@mkdir -p man/man1
	$(POD2MAN) --section=1 --name=minidrom --release="minidrom $(VERSION)" --center="Minidrom" doc/minidrom.pod > man/man1/minidrom.1

install: minidrom man/man1/minidrom.1
	install -d "$(DESTDIR)$(PREFIX)/bin" "$(DESTDIR)$(PREFIX)/share/man/man1"
	install -m 0755 minidrom "$(DESTDIR)$(PREFIX)/bin/minidrom"
	install -m 0644 man/man1/minidrom.1 "$(DESTDIR)$(PREFIX)/share/man/man1/minidrom.1"

uninstall:
	rm -f "$(DESTDIR)$(PREFIX)/bin/minidrom" "$(DESTDIR)$(PREFIX)/share/man/man1/minidrom.1"

dist: $(TARBALL)

$(TARBALL): docs
	rm -rf "$(DISTDIR)"
	mkdir -p "$(DISTDIR)/doc" "$(DISTDIR)/man/man1" "$(DISTDIR)/tests" "$(DISTDIR)/benchmark"
	cp minidrom.c minidrom.h Makefile LICENSE README.md CHANGELOG.md TUTORIAL.md install.sh "$(DISTDIR)/"
	cp doc/minidrom.pod "$(DISTDIR)/doc/"
	cp man/man1/minidrom.1 "$(DISTDIR)/man/man1/"
	cp *.dr "$(DISTDIR)/" 2>/dev/null || true
	cp -R tests/. "$(DISTDIR)/tests/"
	cp benchmark/run_benchmarks.sh benchmark/results.md benchmark/profile.md benchmark/run_parallel_demo.sh benchmark/parallel_demo_results.md "$(DISTDIR)/benchmark/"
	tar -czf "$(TARBALL)" "$(DISTDIR)"
	rm -rf "$(DISTDIR)"

checksum: $(TARBALL)
	sha256sum "$(TARBALL)" > "$(TARBALL).sha256"

clean:
	rm -f *.o minidrom
