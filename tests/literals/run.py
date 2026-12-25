#!/usr/bin/env python3
"""Checks literal semantics (formal/Cxx/Lex) against real compilers.

For each case in cases.txt and each installed compiler C:
  - kijunref in C's dialect says the literal is an error, or gives its type and value;
  - a translation unit asserting exactly that type and value must compile with C, or,
    for an error, the literal must be rejected by C.
A case where the standard dialect and C's dialect disagree must be tagged with the
catalogue entry that explains it, and a tagged case must disagree for some compiler.
"""
import os, shutil, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
ref = os.path.join(here, '../../formal/.lake/build/bin/kijunref')
compilers = {'clang': 'clang++', 'gcc': os.environ.get('GCC', 'g++-16')}
compilers = {k: v for k, v in compilers.items() if shutil.which(v)}
sys.path.insert(0, os.path.join(here, '..'))
import target
# compile for the modelled target; a compiler that cannot (GCC off arm64 Darwin) is
# checked natively, skipping the cases that depend on where its target differs
cflags = {exe: target.flags(exe) for exe in compilers.values()}
differ = {exe: target.mismatches(exe) if f is None else set() for exe, f in cflags.items()}
for exe, d in differ.items():
    if d:
        print(f'note: {exe} does not target {target.TRIPLE}; skipping its {", ".join(sorted(d))} cases')
skipped = 0
def depends(exe, desc):
    words = desc.split(' ')
    return any(p in desc if ' ' in p else p in words for p in differ[exe])
tmp = tempfile.mkdtemp()
PRE = 'template<class A, class B> constexpr bool same = false;\n' \
      'template<class A> constexpr bool same<A, A> = true;\n'

def describe(lit, dialect):
    path = os.path.join(tmp, 'case.cpp')
    open(path, 'w').write(lit + '\n')
    r = subprocess.run([ref, 'tokens', '--dialect', dialect, path], capture_output=True, text=True)
    lines = r.stdout.splitlines()
    if r.returncode != 0 or len(lines) != 1:
        return 'error'
    # a malformed number kept as a token is an error once it is used as a literal
    return 'error' if lines[0].startswith('badnumber ') else lines[0]

def check_tu(lit, desc):
    f = desc.split(' ')
    if f[0] == 'int':
        ty, val = ' '.join(f[1:-1]), f[-1]
        return f'static_assert(same<decltype({lit}), {ty}>);\nstatic_assert({lit} == static_cast<{ty}>({val}ull));\n'
    if f[0] == 'float':
        ty, bits = ' '.join(f[1:-1]), f[-1]
        u = 'unsigned int' if len(bits) == 8 else 'unsigned long long'
        return f'static_assert(same<decltype({lit}), {ty}>);\nstatic_assert(__builtin_bit_cast({u}, {lit}) == 0x{bits}u);\n'
    if f[0] == 'char':
        ty, val = f[1], f[2]
        return f'static_assert(same<decltype({lit}), {ty}>);\nstatic_assert({lit} == static_cast<{ty}>({val}));\n'
    if f[0] == 'string':
        ty, n, units = f[1], int(f[2]), f[3:]
        s = f'static_assert(same<decltype(({lit})), const {ty}(&)[{n}]>);\n'
        for i, u in enumerate(units):
            s += f'static_assert(({lit})[{i}] == static_cast<{ty}>({u}));\n'
        return s
    if f[0] == 'udl':
        # a literal operator for the suffix must make the literal usable
        suf = f[2]
        chars = ['char', 'wchar_t', 'char8_t', 'char16_t', 'char32_t']
        ops = {'int': [f'int operator""{suf}(unsigned long long);'],
               'float': [f'int operator""{suf}(long double);'],
               'char': [f'int operator""{suf}({c});' for c in chars],
               'string': [f'int operator""{suf}(const {c}*, unsigned long);' for c in chars]}[f[1]]
        return '\n'.join(ops) + f'\nauto x = {lit};\n'
    return None

def compiles(exe, text):
    path = os.path.join(tmp, 'tu.cpp')
    open(path, 'w').write(text)
    return subprocess.run([exe, *(cflags[exe] or []), '-std=c++2c', '-fsyntax-only', '-w', path], capture_output=True).returncode == 0

bad = n = 0
def fail(msg):
    global bad
    bad += 1
    print('FAIL', msg)

known = {row.split('\t')[0] for row in subprocess.run([ref, 'catalogue'], capture_output=True, text=True).stdout.splitlines()}
for line in open(os.path.join(here, 'cases.txt')):
    line = line.rstrip('\n')
    if not line or line.startswith('#'):
        continue
    tag, lit, unmodelled = None, line, False
    head = line.split(': ', 1)
    if len(head) == 2 and head[0].lstrip('!') in known:
        tag, lit = head
        unmodelled = tag.startswith('!')
        tag = tag.lstrip('!')
    if unmodelled:
        # `!id: literal`: an entry the reference does not model. Only confirm that the
        # standard rejects it and some compiler accepts it.
        n += 1
        if describe(lit, 'standard') != 'error':
            fail(f'{lit}: tagged !{tag}, but the standard dialect accepts it')
        if not any(compiles(exe, f'auto x = {lit};\n') for exe in compilers.values()):
            fail(f'{lit}: tagged !{tag}, but no compiler accepts it')
        continue
    n += 1
    std = describe(lit, 'standard')
    differs = False
    for c, exe in compilers.items():
        model = describe(lit, c)
        differs |= model != std
        if model == 'error':
            if compiles(exe, f'auto x = {lit};\n'):
                fail(f'{lit}: dialect {c} rejects, {exe} accepts')
        elif depends(exe, model):
            skipped += 1
        else:
            tu = check_tu(lit, model)
            if tu is None:
                fail(f'{lit}: cannot check "{model}"')
            elif not compiles(exe, PRE + tu):
                fail(f'{lit}: dialect {c} gives "{model}", {exe} disagrees')
        if model != std and tag is None:
            fail(f'{lit}: standard gives "{std}", dialect {c} gives "{model}", and no entry explains it')
    if tag is not None and not differs:
        fail(f'{lit}: tagged {tag}, but no dialect differs from the standard')
print(f'cases {n}, compilers {", ".join(compilers.values())}, skipped {skipped}, failures {bad}')
shutil.rmtree(tmp)
sys.exit(1 if bad else 0)
