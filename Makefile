CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra -Wpedantic -std=c11
CPPFLAGS ?= -Isrc
LDFLAGS ?=
LDLIBS ?= -pthread

TARGET := build/network-monitor
SOURCES := src/server.c src/monitor.c

.PHONY: all clean run
all: $(TARGET)

$(TARGET): $(SOURCES) src/monitor.h
	mkdir -p build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

run: $(TARGET)
	./$(TARGET) 8080

clean:
	rm -rf build
