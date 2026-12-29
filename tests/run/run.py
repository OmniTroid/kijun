#!/usr/bin/env python3
"""Runs each program in the reference machine and compares with the expectation on its
first line (`// expect: ...`). For programs that exit normally, the same source is also
compiled and run with each installed compiler: its exit status must be the value modulo
256 and its output must equal the reference's byte for byte. For ill-formed programs each compiler must reject the source,
unless the expectation is `ill-formed (no diagnostic required)`: the reference diagnoses what the
draft makes ill-formed with no diagnostic required, and a compiler may accept it.
A program expected `not in the reference yet` uses a construct the subset does not model; it is
well-formed, so each compiler must accept it, and the reference must not call it ill-formed.
A program expected `terminate` ends by invoking std::terminate ([except.terminate]): each compiler's
binary must die by SIGABRT (std::abort, [support.start.term]); its output is not compared, since abort
does not flush the output that stdio buffers, while the two tools' outputs still are (agreement.sh).

Every program runs under both orders of the policy (`--order ltr` and `--order rtl`) for the
evaluations the draft leaves unsequenced or indeterminately sequenced (MODEL.md 14). A program
whose behaviour (outcome line or output) differs between them has more than one allowed
behaviour: it must say so with a line `// expect rtl: ...` among its first lines, giving the
outcome under the second order, and a compiler's binary must then behave as the reference does
under one of the two orders. A program without that line must behave the same under both.

A program that observes the policy's choice of when a parameter is destroyed ([expr.call]/7, `--param-end exit`:
when its function exits) gives the reference's outcome under that choice with a line `// expect param-end exit: ...`
and, if it differs under the second order, `// expect param-end exit rtl: ...` (the compilers make the default
choice, which the `// expect:` line gives).

A program that observes a limit of constant evaluation ([implimits], the policy's `--constexpr-depth N` and
`--constexpr-steps N`, S52) gives the reference's outcome under another value with a line
`// expect constexpr-depth N: ...` or `// expect constexpr-steps N: ...`, checked under both orders (the compilers
run the default, which the `// expect:` line gives)."""
import glob, os, shutil, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
ref = os.path.join(here, '../../formal/.lake/build/bin/kijunref')
compilers = [c for c in ['clang++', os.environ.get('GCC', 'g++-16')] if shutil.which(c)]
tmp = tempfile.mkdtemp()
bad = n = 0
def fail(msg):
    global bad
    bad += 1
    print('FAIL', msg)

for path in sorted(glob.glob(os.path.join(here, '*.cpp'))):
    name = os.path.basename(path)
    want = open(path).readline().strip()
    if not want.startswith('// expect: '):
        fail(f'{name}: no expectation')
        continue
    want = want[len('// expect: '):]
    ndr = want == 'ill-formed (no diagnostic required)'
    if ndr:
        want = 'ill-formed'
    head = open(path).readlines()[:8]
    rtl = [l.strip()[len('// expect rtl: '):] for l in head if l.startswith('// expect rtl: ')]
    pe = [l.strip()[len('// expect param-end exit: '):] for l in head if l.startswith('// expect param-end exit: ')]
    pert = [l.strip()[len('// expect param-end exit rtl: '):] for l in head if l.startswith('// expect param-end exit rtl: ')]
    if pe:
        for order, w in [('ltr', pe[0]), ('rtl', pert[0] if pert else pe[0])]:
            r = subprocess.run([ref, 'run', '--dialect', 'standard', '--order', order, '--param-end', 'exit', path],
                               capture_output=True)
            got = r.stderr.decode().strip()
            if not got.startswith(w):
                fail(f'{name}: reference with --param-end exit --order {order} gives "{got}", expected "{w}"')
    for lim in ['depth', 'steps']:
        tag = f'// expect constexpr-{lim} '
        for l in head:
            if l.startswith(tag) and ':' in l:
                val, w = l.strip()[len(tag):].split(':', 1)
                w = w.strip()
                for order in ['ltr', 'rtl']:
                    r = subprocess.run([ref, 'run', '--dialect', 'standard', '--order', order, f'--constexpr-{lim}', val, path],
                                       capture_output=True)
                    got = r.stderr.decode().strip()
                    if not got.startswith(w):
                        fail(f'{name}: reference with --constexpr-{lim} {val} --order {order} gives "{got}", expected "{w}"')
    n += 1
    runs = {}
    for order, w in [('ltr', want), ('rtl', rtl[0] if rtl else want)]:
        r = subprocess.run([ref, 'run', '--dialect', 'standard', '--order', order, path], capture_output=True)
        got = r.stderr.decode().strip()   # the outcome line; stdout is the program's output
        runs[order] = (got, r.stdout)
        if not got.startswith(w):
            fail(f'{name}: reference with --order {order} gives "{got}", expected "{w}"')
    differ = runs['ltr'] != runs['rtl']
    if differ and not rtl:
        fail(f'{name}: the behaviour depends on the order of evaluation, which the draft leaves open '
             f'(ltr: "{runs["ltr"][0]}" {runs["ltr"][1]!r}, rtl: "{runs["rtl"][0]}" {runs["rtl"][1]!r}); '
             f'declare it with "// expect rtl:"')
    if rtl and not differ:
        fail(f'{name}: declares a behaviour for --order rtl but both orders behave the same')
    # [intro.abstract]/5: if one allowed execution is undefined, nothing is required of any
    allowed = [(int(g.split()[1]) % 256, out) for g, out in runs.values() if g.startswith('exit ')]
    defined = len(allowed) == len(runs)
    for c in compilers:
        exe = os.path.join(tmp, 'a.out')
        built = subprocess.run([c, '-std=c++2c', '-w', path, '-o', exe], capture_output=True).returncode == 0
        if want.startswith('exit '):
            if not built:
                fail(f'{name}: {c} rejects a well-formed program')
            elif defined:
                b = subprocess.run([exe], capture_output=True)
                if (b.returncode, b.stdout) not in allowed:
                    fail(f'{name}: {c} binary exits {b.returncode} printing {b.stdout!r}; the reference allows '
                         + ' or '.join(f'exit {x} printing {o!r}' for x, o in dict.fromkeys(allowed)))
        elif want.startswith('terminate'):
            if not built:
                fail(f'{name}: {c} rejects a well-formed program')
            elif all(g.startswith('terminate') for g, _ in runs.values()):
                b = subprocess.run([exe], capture_output=True)
                if b.returncode != -6:
                    fail(f'{name}: {c} binary exits {b.returncode}; std::terminate raises SIGABRT')
        elif want.startswith('ill-formed') and built and not ndr:
            fail(f'{name}: {c} accepts an ill-formed program')
        elif want.startswith('not in the reference yet') and not built:
            fail(f'{name}: {c} rejects a program expected to be well-formed')
print(f'programs {n}, compilers {", ".join(compilers)}, failures {bad}')
shutil.rmtree(tmp)
sys.exit(1 if bad else 0)
