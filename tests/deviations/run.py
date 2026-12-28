#!/usr/bin/env python3
"""Checks the deviation catalogue (formal/Cxx/Dialect.lean) against real compilers.

For each catalogue entry with a probe NAME.cpp here:
  1. kijunref --dialect standard must give what NAME.std says (`error` or the tokens).
  2. Each compiler's result decides whether it "has" the deviation: it does if its
     result differs from the standard's (or from NAME.lacks, if present). That must
     match the catalogue where the catalogue says `probed`.
  3. Where the entry is modelled, kijunref --dialect COMPILER must give the compiler's result.
A probe NAME.tu.cpp is a whole translation unit, compared on accept or reject only.
Probes NAME.sem.cpp and NAME.N.sem.cpp are programs: the abstract machine in the standard
dialect must give the outcome on the first line (`// expect: ...`); a compiler has the
deviation if it accepts a program expected to be ill-formed, or exits otherwise than
expected; where the entry is modelled its binary must exit as the dialect says.
Probes NAME.ce.cpp and NAME.N.ce.cpp are translation units the draft makes ill-formed because
a constant expression's evaluation has undefined behavior ([expr.const.core]/2), through
constructs outside the subset (constexpr functions), or that an interpretation of the reference
(MODEL.md 9.2 [I]) makes ill-formed where it stops (S50: a dynamic type it reads as
constexpr-unknown, [expr.const.core]/9): the standard dialect must stop them as
`not in the reference yet` or `ill-formed`, never run them; a compiler has the deviation if it
accepts one.
Pragma lines are not compared.
"""
import os, shutil, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
ref = os.path.join(here, '../../formal/.lake/build/bin/kijunref')
compilers = {'clang': 'clang++', 'gcc': os.environ.get('GCC', 'g++-16')}
compilers = {k: v for k, v in compilers.items() if shutil.which(v)}
sys.path.insert(0, os.path.join(here, '..'))
import target
# whole translation units are checked for the modelled target; a compiler that cannot
# compile for it (GCC off arm64 Darwin) skips the entries that only exist on that target
cflags = {exe: target.flags(exe) for exe in compilers.values()}
target_specific = {'availability-version'}   # GCC has the attribute only on Darwin
skipped = 0

def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, cwd=here, **kw)

def tokens(records):
    """Spellings from lex-full/pp-full records, without pragma lines."""
    out, drop = [], False
    recs = [r.split(' ', 4) for r in records.splitlines() if r]
    for i, r in enumerate(recs):
        if r[2] == '1':
            nxt = recs[i + 1][4] if i + 1 < len(recs) else ''
            drop = r[0] == 'punct' and r[4] == '#' and nxt == 'pragma'
        if not drop:
            out.append(r[4])
    return out

def lex_text(text, dialect):
    path = os.path.join(here, '.tmp.out')
    open(path, 'wb').write(text)
    r = run([ref, 'lex-full', '--dialect', dialect, path])
    os.remove(path)
    return tokens(r.stdout.decode()) if r.returncode == 0 else None

def reference(name, dialect):
    r = run([ref, 'pp-full', '--dialect', dialect, '--answers', 'answers.txt', name + '.cpp'])
    return 'error' if r.returncode != 0 else tokens(r.stdout.decode())

def compiler(name, exe, dialect):
    r = run([exe, '-std=c++2c', '-E', '-P', name + '.cpp'])
    return 'error' if r.returncode != 0 else lex_text(r.stdout, dialect)

bad = 0
def fail(msg):
    global bad
    bad += 1
    print('FAIL', msg)

literal_tags = set()
for line in open(os.path.join(here, '../literals/cases.txt')):
    head = line.split(': ', 1)
    if len(head) == 2 and not line.startswith('#'):
        literal_tags.add(head[0].lstrip('!'))
rows = run([ref, 'catalogue']).stdout.decode().splitlines()
checked = 0
for row in rows:
    name, kind, modelled, clang, gcc, msvc = row.split('\t')[:6]
    status = {'clang': clang, 'gcc': gcc}
    if os.path.exists(os.path.join(here, name + '.tu.cpp')):
        # NAME.tu.cpp: a whole translation unit; only accept or reject is compared, and
        # the reference accepts if every token converts (phases 1 to 6)
        checked += 1
        src = name + '.tu.cpp'
        want = open(os.path.join(here, name + '.std')).read().strip()
        def ref_tu(dialect):
            r = run([ref, 'tokens', '--dialect', dialect, src])
            return 'ok' if r.returncode == 0 else 'error'
        if ref_tu('standard') != want:
            fail(f'{name}: standard dialect gives {ref_tu("standard")}, expected {want}')
        for c, exe in compilers.items():
            if cflags[exe] is None and name in target_specific:
                skipped += 1
                print(f'note: {name}: skipped for {exe}, which does not target {target.TRIPLE}')
                continue
            actual = 'ok' if run([exe, *(cflags[exe] or []), '-std=c++2c', '-fsyntax-only', '-w', src]).returncode == 0 else 'error'
            claim = status[c]
            if claim.endswith('probed') and claim.startswith('has') != (actual != want):
                fail(f'{name}: catalogue says {c} {claim}, but {exe} gives {actual}')
            if modelled == 'modelled' and ref_tu(c) != actual:
                fail(f'{name}: dialect {c} gives {ref_tu(c)}, {exe} gives {actual}')
        continue
    sems = sorted(f for f in os.listdir(here)
                  if f.endswith('.sem.cpp') and f.split('.')[0] == name)
    for src in sems:
        checked += 1
        want = open(os.path.join(here, src)).readline().strip()[len('// expect: '):]
        def machine(dialect):
            return run([ref, 'run', '--dialect', dialect, src]).stderr.decode().strip()
        if not machine('standard').startswith(want):
            fail(f'{src}: standard dialect gives "{machine("standard")}", expected "{want}"')
        for c, exe in compilers.items():
            out = os.path.join(here, '.tmp.exe')
            built = run([exe, '-std=c++2c', '-w', src, '-o', out]).returncode == 0
            actual = f'exit {run([out]).returncode}' if built else 'ill-formed'
            claim = status[c]
            # the compiler has the deviation if it accepts what the draft rejects, or gives a
            # well-formed program another result than the standard dialect
            has = built if want.startswith('ill-formed') else actual != want
            if claim.endswith('probed') and claim.startswith('has') != has:
                fail(f'{src}: catalogue says {c} {claim}, but {exe} gives "{actual}"')
            if modelled == 'modelled':
                model = machine(c)
                if not model.startswith(actual) or (built and model != actual):
                    fail(f'{src}: dialect {c} gives "{model}", {exe} gives "{actual}"')
            if built:
                os.remove(out)
    if sems:
        continue
    ces = sorted(f for f in os.listdir(here)
                 if f.endswith('.ce.cpp') and f.split('.')[0] == name)
    for src in ces:
        checked += 1
        got = run([ref, 'run', '--dialect', 'standard', src]).stderr.decode().strip()
        if not (got.startswith('not in the reference yet') or got.startswith('ill-formed')):
            fail(f'{src}: standard dialect gives "{got}", expected a stop before running it')
        for c, exe in compilers.items():
            has = run([exe, '-std=c++2c', '-fsyntax-only', '-w', src]).returncode == 0
            claim = status[c]
            if claim.endswith('probed') and claim.startswith('has') != has:
                fail(f'{src}: catalogue says {c} {claim}, but {exe} {"accepts" if has else "rejects"} it')
            if modelled == 'modelled':
                fail(f'{src}: a constant-evaluation probe of an entry the reference models')
    if ces:
        continue
    if not os.path.exists(os.path.join(here, name + '.cpp')):
        # literal entries are probed by tests/literals, through cases tagged with the id
        if 'probed' in clang + gcc and name not in literal_tags:
            fail(f'{name}: catalogue says probed but there is no probe')
        continue
    checked += 1
    want = open(os.path.join(here, name + '.std')).read().strip()
    std = 'error' if want == 'error' else lex_text(want.encode(), 'standard')
    # NAME.lacks: what a compiler without this entry gives, when that is not the standard's result
    lacks_path = os.path.join(here, name + '.lacks')
    lacks = lex_text(open(lacks_path, 'rb').read(), 'standard') if os.path.exists(lacks_path) else std
    got = reference(name, 'standard')
    if got != std:
        fail(f'{name}: standard dialect gives {got}, expected {std}')
    for c, exe in compilers.items():
        actual = compiler(name, exe, c)
        has = actual != lacks
        claim = status[c]
        if claim.endswith('probed') and claim.startswith('has') != has:
            fail(f'{name}: catalogue says {c} {claim}, but {exe} gives {actual}')
        if modelled == 'modelled':
            model = reference(name, c)
            if model != actual:
                fail(f'{name}: dialect {c} gives {model}, {exe} gives {actual}')
print(f'entries checked {checked}, compilers {", ".join(compilers.values())}, skipped {skipped}, failures {bad}')
sys.exit(1 if bad else 0)
