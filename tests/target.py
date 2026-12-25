"""The target the reference models (formal/Cxx/Target.lean) is arm64 Darwin: LP64, signed
char, 32-bit signed wchar_t, and long double with the format of double. Tests that
compile with real compilers use this to check them for that target on any host."""
import subprocess

TRIPLE = 'arm64-apple-darwin'

def _macros(cmd):
    r = subprocess.run(cmd + ['-dM', '-E', '-x', 'c++', '/dev/null'], capture_output=True, text=True)
    defs = {}
    for line in r.stdout.splitlines():
        parts = line.split(' ', 2)
        if len(parts) >= 2 and parts[0] == '#define':
            defs[parts[1]] = parts[2] if len(parts) == 3 else ''
    return defs

def _on_target(m):
    return '__APPLE__' in m and '__aarch64__' in m

def flags(exe):
    """Extra flags that make `exe` compile for the modelled target, or None if it cannot.
    Clang is a cross compiler, so --target is enough for checks that only parse
    (-fsyntax-only); GCC can only check for its own target."""
    m = _macros([exe])
    if _on_target(m):
        return []
    if '__clang__' in m and _on_target(_macros([exe, '--target=' + TRIPLE])):
        return ['--target=' + TRIPLE]
    return None

def mismatches(exe):
    """Which of the modelled target's properties `exe`'s own target lacks, as words that
    appear in the reference's type descriptions."""
    m = _macros([exe])
    out = set()
    if m.get('__LDBL_MANT_DIG__') != '53':
        out.add('long double')
    if '__CHAR_UNSIGNED__' in m:
        out.add('char')
    if m.get('__WCHAR_WIDTH__') != '32' or '__WCHAR_UNSIGNED__' in m:
        out.add('wchar_t')
    if '__LP64__' not in m:
        out.add('long')
    return out
