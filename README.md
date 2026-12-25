# kijun

A from-scratch C++ compiler with conformance to the standard as its main goal.
(Kijun, 基準, is Japanese for "standard" or "reference point".)

Every rule is specified once in an executable Lean 4 reference and implemented once
in C++, and the two must agree on every test. So far that covers translation phases
1 to 6 (preprocessor, lexing, literals) and a growing language subset (integers,
floating point, enumerations, pointers, arrays, references, functions, statements,
classes with constructors, destructors, assignment, static members, bit-fields,
unions and single non-virtual inheritance), run in an abstract machine. There is no
code generation yet; see `docs/DESIGN.md` for the build order.

- `docs/DESIGN.md`: architecture, design decisions and build order
- `docs/MODEL.md`: the mathematical model behind the design
- `CLAUDE.md`: conventions and brief for AI-assisted work
- `spec/`: the C++ working draft this project tracks is not kept here; `spec/fetch-draft.sh` fetches its LaTeX source at the pinned commit into `spec/draft/` (see `spec/README.md`)
- `formal/`: Lean 4 package: executable reference (`Cxx`) and proofs (`Formal`); build with `lake build`
- `src/`: the C++ compiler; build with `make` into `build/kijun`
- `tests/preprocessor/`: preprocessor tests; run `./run.sh`, `./system-headers.sh`, `./lex-agreement.sh` and `./pp-agreement.sh` after building both
- `tests/deviations/`: one probe per entry of the deviation catalogue; run `./run.py`
- `tests/literals/`: literal types and values, checked against the compilers; run `./run.py` and `./agreement.sh`
- `tests/run/`: programs run in the reference machine and compared with compiled binaries; run `./run.py` and `./agreement.sh`
- `tests/floats/`: the software floating-point kernel, checked against the host's IEEE arithmetic; run `./run.py`

`make test` builds both and runs every suite above (needs `clang++`, GCC as `g++-16` or `g++`, `python3` and `lake`). The reference models an arm64 Darwin target, so on other hosts Clang is checked with `--target=arm64-apple-darwin`, GCC skips the few cases that depend on that target, and `system-headers.sh` (which reads the host's own headers) runs only on arm64 Darwin or with `SYSTEM_HEADERS=1`.

## License

The code in this repository is licensed under the Apache License, Version 2.0; see `LICENSE`.

The C++ working draft is not part of this repository. `spec/fetch-draft.sh` downloads it
from https://github.com/cplusplus/draft (ISO/IEC JTC1/SC22/WG21 material under its own
terms, © ISO/IEC); it is not covered by this licence.
