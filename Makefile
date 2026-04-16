CC      = clang
CFLAGS  = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -Isrc -Wno-unused-function
SRCDIR  = src
SRCS    = $(SRCDIR)/main.c \
          $(SRCDIR)/utils.c \
          $(SRCDIR)/parser.c \
          $(SRCDIR)/codegen.c \
          $(SRCDIR)/devserver.c \
          $(SRCDIR)/cli_dev.c \
          $(SRCDIR)/cli.c
TARGET  = techc

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(TARGET) build.html build/

test: $(TARGET)
	sh tests/smoke.sh
