#!/usr/bin/env python3
"""Checks the floating-point kernel (formal/Cxx/Sema/FloatArith.lean, src/lang/floatarith.cpp)
operation by operation. A fixed pseudo-random set of cases, with the boundary values of
binary32 and binary64, is run through `kijunref floats` and `kijun floats`: their outputs must
be identical, and each result must equal the host's ISO/IEC 60559 arithmetic, used here only
as an oracle (Python's binary64 operations, and ctypes for rounding to binary32; binary32
operations are done in binary64 and rounded once more, which is exact for + - * / since
53 >= 2 * 24 + 2). NaN results are compared as NaNs: their sign and payload are a policy
of ours that the host need not share. Division by zero must be reported as undefined
([expr.mul]/4); the second field of an arithmetic result is whether the expression may be
part of a core constant expression ([expr.const.core]/2)."""
import ctypes, math, os, random, struct, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
ref = os.path.join(here, '../../formal/.lake/build/bin/kijunref')
cxx = os.path.join(here, '../../build/kijun')

FMT = {'f32': (8, 23, 'f', 'I'), 'f64': (11, 52, 'd', 'Q')}
INT = {'bool': (1, False), 'char': (8, True), 'schar': (8, True), 'uchar': (8, False),
       'short': (16, True), 'ushort': (16, False), 'int': (32, True), 'uint': (32, False),
       'long': (64, True), 'ulong': (64, False), 'llong': (64, True), 'ullong': (64, False)}

def width(fmt): return 1 + FMT[fmt][0] + FMT[fmt][1]
def tofloat(fmt, bits): return struct.unpack('<' + FMT[fmt][2], struct.pack('<' + FMT[fmt][3], bits))[0]
def tobits(fmt, x):
    if fmt == 'f32':
        x = ctypes.c_float(x).value          # rounds to nearest; overflows to infinity
    return struct.unpack('<' + FMT[fmt][3], struct.pack('<' + FMT[fmt][2], x))[0]
def isnan_bits(fmt, b):
    e, m = FMT[fmt][0], FMT[fmt][1]
    return (b >> m) & ((1 << e) - 1) == (1 << e) - 1 and b & ((1 << m) - 1) != 0
def signaling(fmt, b): return isnan_bits(fmt, b) and not (b >> (FMT[fmt][1] - 1)) & 1
def hexs(fmt, b): return format(b, '0%dx' % (width(fmt) // 4))

def special(fmt):
    e, m = FMT[fmt][0], FMT[fmt][1]
    s = 1 << (e + m)
    inf = ((1 << e) - 1) << m
    vals = [0, 1, 2, 3, (1 << m) - 1, 1 << m, (1 << m) + 1, inf - 1, inf, inf | (1 << (m - 1)),
            inf | 1,                                     # a signaling NaN
            ((1 << (e - 1)) - 1) << m,                   # 1
            (((1 << (e - 1)) - 1) << m) + 1, ((1 << (e - 1)) << m),
            tobits(fmt, 0.1), tobits(fmt, 1 / 3), tobits(fmt, 0.5), tobits(fmt, 3.0), tobits(fmt, 10.0)]
    return vals + [v | s for v in vals]

def randbits(fmt, rng, near=None):
    e, m = FMT[fmt][0], FMT[fmt][1]
    r = rng.random()
    if r < 0.1:
        return rng.getrandbits(1 + e + m)
    if near is not None and r < 0.5:
        ex = (near >> m) & ((1 << e) - 1)
        ex = min(max(ex + rng.randint(-3 - m, 3 + m), 0), (1 << e) - 2)
    elif r < 0.6:
        ex = rng.choice([0, 1, 2, (1 << e) - 3, (1 << e) - 2])
    else:
        ex = rng.randint(0, (1 << e) - 2)
    frac = rng.getrandbits(m) if rng.random() < 0.8 else rng.choice([0, 1, (1 << m) - 1, 1 << (m - 1)])
    return (rng.getrandbits(1) << (e + m)) | (ex << m) | frac

def oracle_arith(fmt, op, xb, yb):
    x, y = tofloat(fmt, xb), tofloat(fmt, yb)
    try:
        r = {'add': lambda: x + y, 'sub': lambda: x - y, 'mul': lambda: x * y, 'div': lambda: x / y}[op]()
    except ZeroDivisionError:
        return 'ub'
    rb = tobits(fmt, r)
    finite = lambda v: not math.isinf(v) and not math.isnan(v)
    ok = not (finite(x) and finite(y) and not finite(tofloat(fmt, rb)))
    ok = ok and not (signaling(fmt, xb) or signaling(fmt, yb))
    ok = ok and not (not (math.isnan(x) or math.isnan(y)) and math.isnan(r))
    return (rb, 1 if ok else 0)

def round_int(v, p):
    """v rounded to p significant bits, to nearest, ties to even (exact integer arithmetic)."""
    a, sign = abs(v), -1 if v < 0 else 1
    n = a.bit_length()
    if n <= p:
        return v
    sh = n - p
    q, rem, half = a >> sh, a & ((1 << sh) - 1), 1 << (sh - 1)
    if rem > half or (rem == half and q & 1):
        q += 1
    return sign * (q << sh)

def cases(rng):
    out = []
    for fmt in ('f32', 'f64'):
        sp = special(fmt)
        pairs = [(a, b) for a in sp for b in sp]
        for _ in range(2500):
            a = randbits(fmt, rng)
            pairs.append((a, randbits(fmt, rng, near=a)))
        for a, b in pairs:
            for op in ('add', 'sub', 'mul', 'div'):
                out.append(f'{op} {fmt} {hexs(fmt, a)} {hexs(fmt, b)}')
        for a, b in pairs[::5]:
            for op in ('lt', 'gt', 'le', 'ge', 'eq', 'ne'):
                out.append(f'{op} {fmt} {hexs(fmt, a)} {hexs(fmt, b)}')
        singles = sp + [randbits(fmt, rng) for _ in range(1500)]
        # values near integer boundaries, for the conversions to integers
        for k in (7, 8, 15, 16, 31, 32, 63, 64):
            for v in (2.0 ** k, -(2.0 ** k), 2.0 ** k - 1, -(2.0 ** k) - 1, 2.0 ** k - 0.5, 0.75, -0.75):
                singles.append(tobits(fmt, v))
        for a in singles:
            out.append(f'neg {fmt} {hexs(fmt, a)}')
            out.append(f'conv {fmt} {hexs(fmt, a)} {"f64" if fmt == "f32" else "f32"}')
            for ty in INT:
                out.append(f'toint {fmt} {hexs(fmt, a)} {ty}')
        for ty, (bits, sg) in INT.items():
            lo, hi = (-(1 << (bits - 1)), (1 << (bits - 1)) - 1) if sg else (0, (1 << bits) - 1)
            vals = {lo, hi, 0, 1, lo + 1, hi - 1, (1 << 24) + 1, (1 << 53) + 1} | {rng.randint(lo, hi) for _ in range(60)}
            for v in sorted(x for x in vals if lo <= x <= hi):
                out.append(f'fromint {fmt} {v} {ty}')
    return out

def oracle(line):
    w = line.split()
    op, fmt = w[0], w[1]
    if op in ('add', 'sub', 'mul', 'div'):
        return oracle_arith(fmt, op, int(w[2], 16), int(w[3], 16))
    if op in ('lt', 'gt', 'le', 'ge', 'eq', 'ne'):
        x, y = tofloat(fmt, int(w[2], 16)), tofloat(fmt, int(w[3], 16))
        return str(int({'lt': x < y, 'gt': x > y, 'le': x <= y, 'ge': x >= y, 'eq': x == y, 'ne': x != y}[op]))
    if op == 'neg':
        return (tobits(fmt, -tofloat(fmt, int(w[2], 16))),)
    if op == 'conv':
        return (tobits(w[3], tofloat(fmt, int(w[2], 16))),)
    if op == 'toint':
        x = tofloat(fmt, int(w[2], 16))
        bits, sg = INT[w[3]]
        if w[3] == 'bool':
            return str(int(x != 0))
        if math.isinf(x) or math.isnan(x):
            return 'ub'
        v = math.trunc(x)
        lo, hi = (-(1 << (bits - 1)), (1 << (bits - 1)) - 1) if sg else (0, (1 << bits) - 1)
        return str(v) if lo <= v <= hi else 'ub'
    if op == 'fromint':
        v = int(w[2])
        p = 24 if fmt == 'f32' else 53
        return (tobits(fmt, float(round_int(v, p))),)
    raise ValueError(line)

def agrees(fmt, want, got):
    """`got` is a tool's output line; `want` the oracle's value."""
    if isinstance(want, str):
        return got == want
    fields = got.split()
    if len(fields) != len(want):
        return False
    rb = int(fields[0], 16)
    if isnan_bits(fmt, want[0]) != isnan_bits(fmt, rb) or (not isnan_bits(fmt, rb) and rb != want[0]):
        return False
    return len(want) == 1 or int(fields[1]) == want[1]

def main():
    lines = cases(random.Random(60559))
    with tempfile.NamedTemporaryFile('w', suffix='.txt', delete=False) as f:
        f.write('\n'.join(lines) + '\n')
        path = f.name
    a = subprocess.run([ref, 'floats', path], capture_output=True, text=True).stdout.splitlines()
    b = subprocess.run([cxx, 'floats', path], capture_output=True, text=True).stdout.splitlines()
    os.remove(path)
    bad = 0
    for i, line in enumerate(lines):
        ra = a[i] if i < len(a) else '<missing>'
        rb = b[i] if i < len(b) else '<missing>'
        if ra != rb or ra == '<missing>':
            bad += 1
            if bad <= 20: print(f'DIFFERS {line}: reference {ra}, C++ {rb}')
            continue
        w = line.split()
        want = oracle(line)
        fmt = w[3] if w[0] == 'conv' else w[1]
        if not agrees(fmt, want, ra):
            bad += 1
            if bad <= 20: print(f'WRONG {line}: gives {ra}, the host {want}')
    print(f'floating-point operations {len(lines)}, failures {bad}')
    sys.exit(1 if bad else 0)

main()
