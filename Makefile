# make's built-in default for CXX is c++, so `CXX ?= clang++` would never take effect.
ifeq ($(origin CXX),default)
CXX = clang++
endif
# -nostdinc++ enforces that compiler code uses no C++ standard library headers.
CXXFLAGS = -std=c++20 -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -nostdinc++
SRCS = src/main.cpp src/pp/lex.cpp src/pp/preprocess.cpp src/lex/literal.cpp src/lex/token.cpp src/lang/parse.cpp src/lang/sema.cpp src/lang/intarith.cpp src/lang/floatarith.cpp src/lang/machine.cpp
HDRS = $(wildcard src/*.h src/*/*.h)

# The GCC the tests compare against: g++-16 where it is installed under that name.
GCC ?= $(shell command -v g++-16 >/dev/null 2>&1 && echo g++-16 || echo g++)
export GCC

build/kijun: $(SRCS) $(HDRS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) -o $@

# The schema generator (DESIGN.md, "Storage: one schema, typed IDs") and what it generates from
# schema/events.schema; the generated files are checked in, so lake builds without it.
SCHEMA_OUT = formal/Cxx/Ids.lean formal/Cxx/Sema/Events.lean src/lang/ids.h src/lang/events.h
build/schemagen: src/schema/gen.cpp src/support/base.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) src/schema/gen.cpp -o $@

generate: build/schemagen
	build/schemagen schema/events.schema $(SCHEMA_OUT)

# The Lean reference; lake rebuilds only what changed.
ref:
	cd formal && lake build kijunref

# Every test suite. Needs clang++, $(GCC), python3 and lake on PATH.
# The system-header comparison preprocesses the host's own headers, which the
# reference only matches on the target it models (arm64 Darwin); elsewhere it is
# skipped unless SYSTEM_HEADERS=1.
test: build/kijun ref build/schemagen
	build/schemagen --check schema/events.schema $(SCHEMA_OUT)
	tests/preprocessor/run.sh
	tests/preprocessor/lex-agreement.sh
	tests/preprocessor/pp-agreement.sh
	tests/literals/agreement.sh
	tests/run/agreement.sh
	tests/run/events.sh
	python3 tests/deviations/run.py
	python3 tests/literals/run.py
	python3 tests/run/run.py
	python3 tests/floats/run.py
	@if [ "$(SYSTEM_HEADERS)" = 1 ] || [ "$$(uname -sm)" = "Darwin arm64" ]; then \
	  echo tests/preprocessor/system-headers.sh; tests/preprocessor/system-headers.sh && \
	  echo CC=$(GCC) tests/preprocessor/system-headers.sh; CC=$(GCC) tests/preprocessor/system-headers.sh; \
	else echo "skipping tests/preprocessor/system-headers.sh: the host is not arm64 Darwin (SYSTEM_HEADERS=1 runs it)"; fi

clean:
	rm -rf build

.PHONY: clean generate ref test
