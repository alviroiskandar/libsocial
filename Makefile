# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# Shorthands for the usual commands.

.PHONY: help
help:
	@echo "Targets:"
	@echo "  check-todo     check docs/TODO.md against docs/todo/"
	@echo "  check-design   check the design's files, its index and references to it"

.PHONY: check-todo
check-todo:
	@scripts/check-todo.py

.PHONY: check-design
check-design:
	@scripts/check-design.py
