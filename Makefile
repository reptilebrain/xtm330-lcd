CC ?= cc
CFLAGS ?= -Os
WARN = -std=c11 -Wall -Wextra -Wpedantic

xtm330-lcd: src/xtm330-lcd.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) $< $(LDFLAGS) -o $@

test: xtm330-lcd
	python3 tools/frames.py
	python3 -B tests/panel.py
	python3 -B tests/panel_bridge.py

.PHONY: test
