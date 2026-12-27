# SPDX-License-Identifier: LGPL-2.1-or-later
# Copyright (C) 2026  Alviro Iskandar Setiawan <alviro.iskandar@gnuweeb.org>
#
# Shorthands for the usual commands. CMakeLists.txt is what builds the
# library; nothing here is needed to use it.

# Where "make build" builds, and what it passes to CMake.
BUILD ?= build
CMAKE_ARGS ?=

# The commits that "make check-commits" checks.
RANGE ?= master..HEAD

JOBS ?= $(shell nproc)

# "make -j ci" runs its builds side by side; keep their output apart.
MAKEFLAGS += --output-sync=target

.PHONY: all
all: build

.PHONY: help
help:
	@echo "Targets:"
	@echo "  build          build the library and its tests in $(BUILD)/ (CMAKE_ARGS=...)"
	@echo "  test           build, and run the tests that need no internet"
	@echo "  test-live      fetch the posts described in the file LIBSOCIAL_LIVE_POSTS"
	@echo "  ci             every check; make -j ci runs them side by side"
	@echo "  ci-gcc, ci-clang  build with that compiler, warnings as errors, and test"
	@echo "  ci-sanitize    the same with AddressSanitizer and UndefinedBehaviorSanitizer"
	@echo "  ci-asio        the checks of the HTTP client made with Asio, not part of ci"
	@echo "  check-install  install into a scratch directory and build programs against it"
	@echo "  check-symbols  check what the library exports against its headers"
	@echo "  check-man      check the manual pages against the C headers, and with groff"
	@echo "  check-todo     check docs/TODO.md against docs/todo/"
	@echo "  check-design   check the design's files, its index and references to it"
	@echo "  check-commits  check the commit messages of RANGE ($(RANGE))"
	@echo "  check-release  check that everything names the release TAG=vX.Y.Z, and its tag"
	@echo "  clean          remove what the targets above built"

.PHONY: build
build:
	@cmake -S . -B $(BUILD) $(CMAKE_ARGS)
	@cmake --build $(BUILD) --parallel $(JOBS)

.PHONY: test
test: build
	@ctest --test-dir $(BUILD) --parallel $(JOBS) --output-on-failure \
		--label-exclude live

# Talks to the platforms (docs/development.md, Live tests).
.PHONY: test-live
test-live: build
	@test -n "$(LIBSOCIAL_LIVE_POSTS)" || \
		{ echo "set LIBSOCIAL_LIVE_POSTS to a file" >&2; exit 1; }
	@LIBSOCIAL_LIVE_POSTS="$(abspath $(LIBSOCIAL_LIVE_POSTS))" \
		ctest --test-dir $(BUILD) --label-regex live --verbose

.PHONY: ci
ci: check-todo check-design check-commits ci-gcc ci-clang ci-sanitize \
	check-install check-symbols check-man

# The builds of "make ci", each in a directory of its own.
CI_ARGS_gcc := -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
CI_ARGS_clang := -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
CI_ARGS_sanitize := -DCMAKE_BUILD_TYPE=Debug \
	-DLIBSOCIAL_ASAN=ON -DLIBSOCIAL_UBSAN=ON

.PHONY: ci-gcc ci-clang ci-sanitize
ci-gcc ci-clang ci-sanitize ci-asio-gcc ci-asio-sanitize: ci-%:
	@cmake -S . -B build-ci/$* -DLIBSOCIAL_WERROR=ON $(CI_ARGS_$*) \
		-DLIBSOCIAL_SIMDJSON_DIR=$(CURDIR)/build-ci/simdjson
	@cmake --build build-ci/$* --parallel $(JOBS)
	@ctest --test-dir build-ci/$* --parallel $(JOBS) --output-on-failure \
		--label-exclude live

# The HTTP client made with Asio (docs/development.md), which takes packages
# that the rest does without.
CI_ARGS_asio := -DLIBSOCIAL_ASIO=ON \
	-DLIBSOCIAL_ASIO_DIR=$(CURDIR)/build-ci/asio-source
CI_ARGS_asio-gcc = $(CI_ARGS_asio) $(CI_ARGS_gcc)
CI_ARGS_asio-sanitize = $(CI_ARGS_asio) $(CI_ARGS_sanitize)

# check-symbols leaves out weak symbols, as Asio's would be.
.PHONY: ci-asio ci-asio-gcc ci-asio-sanitize
ci-asio: ci-asio-gcc ci-asio-sanitize
	@scripts/check-install.sh build-ci/asio-gcc
	@scripts/check-symbols.py build-ci/asio-gcc/libsocial.so
	@if nm -D -C --defined-only build-ci/asio-gcc/libsocial.so | \
		grep -i asio; then \
		echo "ci-asio: libsocial.so exports Asio's symbols above" >&2; \
		exit 1; \
	fi

# Uses the build of ci-gcc.
.PHONY: check-install
check-install: ci-gcc
	@scripts/check-install.sh build-ci/gcc

.PHONY: check-symbols
check-symbols: ci-gcc
	@scripts/check-symbols.py build-ci/gcc/libsocial.so

.PHONY: check-man
check-man:
	@scripts/check-man.py

.PHONY: check-todo
check-todo:
	@scripts/check-todo.py

.PHONY: check-design
check-design:
	@scripts/check-design.py

.PHONY: check-commits
check-commits:
	@scripts/check-commits.py $(RANGE)

.PHONY: check-release
check-release:
	@scripts/check-release.py $(TAG)

.PHONY: clean
clean:
	rm -rf $(BUILD) build-ci
