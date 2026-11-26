# Autor: Oliver Horniak (xhornio00)

# Cile:
#   make / make build   - preklad
#   make check          - staticka analyza (cppcheck, clang-tidy),
#   make build-check    - check + build (pouzivejte pri vyvoji)
#   make format         - preformatuje zdrojaky pomoci clang-format
#   make format-check   - overi formatovani bez zmen
#   make test           - preklad + spusteni end-to-end testu v tests/
#   make valgrind       - testy pod valgrindem
#   make zip            - vytvori odevzdavaci archiv
#   make clean          - smaze vystupy prekladu

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -pedantic -O2
LDFLAGS =
LDLIBS =

ifeq ($(DEBUG),1)
CFLAGS = -std=c11 -Wall -Wextra -pedantic -O0 -g3 -fsanitize=address,undefined
LDFLAGS = -fsanitize=address,undefined
endif

TARGET = ifj26
SRCDIR = src
OBJDIR = obj
LOGIN = xhornio00

SRCS = $(wildcard $(SRCDIR)/*.c)
HDRS = $(wildcard $(SRCDIR)/*.h)
OBJS = $(patsubst $(SRCDIR)/%.c,$(OBJDIR)/%.o,$(SRCS))
DEPS = $(OBJS:.o=.d)

CLANG_FORMAT = clang-format
CPPCHECK = cppcheck
CLANG_TIDY = clang-tidy

.PHONY: all build check build-check format format-check test valgrind zip clean

all: build

build: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(OBJDIR)/%.o: $(SRCDIR)/%.c | $(OBJDIR)
	$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<

$(OBJDIR):
	mkdir -p $@

-include $(DEPS)

check: format-check
	@if command -v $(CPPCHECK) >/dev/null 2>&1; then \
		$(CPPCHECK) --enable=warning,style,performance,portability \
			--std=c11 --inline-suppr --error-exitcode=1 --quiet $(SRCDIR); \
	else echo "check: $(CPPCHECK) nenalezen, preskakuji"; fi
	@if command -v $(CLANG_TIDY) >/dev/null 2>&1; then \
		$(CLANG_TIDY) --quiet $(SRCS) -- -std=c11; \
	else echo "check: $(CLANG_TIDY) nenalezen, preskakuji"; fi

build-check: check build

format:
	$(CLANG_FORMAT) -i $(SRCS) $(HDRS)

format-check:
	@if command -v $(CLANG_FORMAT) >/dev/null 2>&1; then \
		$(CLANG_FORMAT) --dry-run --Werror $(SRCS) $(HDRS); \
	else echo "format-check: $(CLANG_FORMAT) nenalezen, preskakuji"; fi

test: build
	./tests/run_tests.sh ./$(TARGET)

valgrind: build
	VALGRIND=1 ./tests/run_tests.sh ./$(TARGET)

zip: clean
	@test -f docs/latex/dokumentace.pdf || { echo "zip: chybi docs/latex/dokumentace.pdf"; exit 1; }
	@test -f rozdeleni || { echo "zip: chybi soubor rozdeleni"; exit 1; }
	rm -rf zip_tmp $(LOGIN).zip
	mkdir -p zip_tmp/tests
	cp Makefile rozdeleni zip_tmp/
	cp docs/latex/dokumentace.pdf zip_tmp/dokumentace.pdf
	cp -r $(SRCDIR) zip_tmp/$(SRCDIR)
	cp tests/run_tests.sh zip_tmp/tests/
	cd zip_tmp && zip -r ../$(LOGIN).zip . -x '.*' '*/.*' '__MACOSX/*'
	rm -rf zip_tmp

clean:
	rm -rf $(OBJDIR) $(TARGET) $(LOGIN).zip zip_tmp
