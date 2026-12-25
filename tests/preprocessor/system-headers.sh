#!/bin/sh
# Preprocesses every public header of a compiler's C++ library (and a few C headers)
# with kijunref and with that compiler, and compares the token streams.
#   CC=g++-16 STD=c++20 ./system-headers.sh
# Predefined macros, the search list, the set of built-in queries and their answers
# are taken from the compiler, since they are inputs to the reference. Pragma lines
# are not compared: which ones a compiler echoes is its own choice.
cd "$(dirname "$0")"
REF=${REF:-$PWD/../../formal/.lake/build/bin/kijunref}
CXXBIN=$PWD/../../build/kijun
CC=${CC:-clang++}
STD=${STD:-c++2c}
export CC STD
case $CC in *clang*) DIALECT=clang;; *) DIALECT=gcc;; esac
T=$(mktemp -d); cd "$T"
$CC -std=$STD -dM -E -x c++ /dev/null > predef.h
$CC -std=$STD -E -v -x c++ /dev/null 2>&1 |
  sed -n '/#include <...> search starts here/,/End of search list/p' |
  grep '^ ' | grep -v 'framework directory' | sed 's/^ //' |
  python3 -I -c 'import os, sys; [print(os.path.normpath(l.strip())) for l in sys.stdin]' > dirs.txt
cat > ask.py <<'PY'
# ask.py init          : write answers.txt for every query found in the headers
# ask.py one 'QUERY'   : append the answer to one query
# Queries are evaluated inside #if, bit by bit: GCC rejects them in ordinary text.
import os, re, subprocess, sys
cc, std = os.environ['CC'], '-std=' + os.environ['STD']
def pp(text):
    open('q.cpp', 'w').write(text)
    return subprocess.run([cc, std, '-E', '-P', 'q.cpp'], capture_output=True, text=True).stdout
def values(queries):
    text = ''.join(f'#if ({q}) & (1 << {b})\nB {i} {b}\n#endif\n'
                   for i, q in enumerate(queries) for b in range(24))
    text += ''.join(f'#if ({q}) >= 0\nV {i}\n#endif\n' for i, q in enumerate(queries))
    out = pp(text)
    vals = {}
    for i, b in re.findall(r'^B (\d+) (\d+)$', out, re.M):
        vals[int(i)] = vals.get(int(i), 0) | (1 << int(b))
    valid = {int(i) for i in re.findall(r'^V (\d+)$', out, re.M)}
    return [(q, vals.get(i, 0)) for i, q in enumerate(queries) if i in valid]
if sys.argv[1] == 'one':
    r = values([sys.argv[2]])
    if not r:
        sys.exit(1)
    open('answers.txt', 'a').write(f'{r[0][0]} {r[0][1]}\n')
    sys.exit(0)
names = ("__has_feature __has_extension __has_builtin __has_attribute __has_cpp_attribute "
         "__has_c_attribute __has_declspec_attribute __is_identifier __has_warning "
         "__has_constexpr_builtin __is_target_arch __is_target_vendor __is_target_os "
         "__is_target_environment __is_target_variant_os __is_target_variant_environment").split()
every = names + ["__has_include", "__has_include_next", "__has_embed"]
out = pp(''.join(f'#ifdef {n}\nD {i}\n#endif\n' for i, n in enumerate(every)))
have = {every[int(i)] for i in re.findall(r'^D (\d+)$', out, re.M)}
lines = [f'absent {n}' for n in every if n not in have]
names = [n for n in names if n in have]
qs = set()
if names:
    rx = re.compile(r'\b(' + '|'.join(names) + r')\s*\(([^()]*)\)')
    for d in open('dirs.txt').read().split('\n'):
        for root, _, files in os.walk(d):
            for f in files:
                try:
                    txt = open(os.path.join(root, f), errors='ignore').read()
                except OSError:
                    continue
                for m in rx.finditer(txt):
                    qs.add(f"{m.group(1)}({re.sub(chr(92) + 's+', '', m.group(2))})")
lines += [f'{q} {v}' for q, v in values(sorted(qs))]
open('answers.txt', 'w').write('\n'.join(lines) + '\n')
PY
python3 -I ask.py init
LIB=$(grep '/c++' dirs.txt | head -1)
{ for f in "$LIB"/*; do [ -f "$f" ] && basename "$f"; done | grep -v '^__\|module';
  printf 'stdio.h\nstdlib.h\nmath.h\nstring.h\npthread.h\nunistd.h\n'; } > headers.txt
# Drop pragma lines and keep the spelling.
strip() { awk '{ if ($3 == 1) drop = ($1 == "punct" && $5 == "#"); if (!drop) { sub(/^[^ ]+ [^ ]+ [^ ]+ [^ ]+ /, ""); print } }'; }
run_ref() {
  set --
  while IFS= read -r d; do set -- "$@" -I "$d"; done < dirs.txt
  $REF pp-full --dialect $DIALECT "$@" --predef predef.h --answers answers.txt t.cpp
}
run_cxx() {
  set --
  while IFS= read -r d; do set -- "$@" -I "$d"; done < dirs.txt
  $CXXBIN pp-full --dialect $DIALECT "$@" --predef predef.h --answers answers.txt t.cpp
}
run_tokens() {
  set --
  while IFS= read -r d; do set -- "$@" -I "$d"; done < dirs.txt
  $REF tokens --dialect $DIALECT "$@" --predef predef.h --answers answers.txt t.cpp
}
run_cxx_tokens() {
  set --
  while IFS= read -r d; do set -- "$@" -I "$d"; done < dirs.txt
  $CXXBIN tokens --dialect $DIALECT "$@" --predef predef.h --answers answers.txt t.cpp
}
n=0; same=0; tokens=0; cxxsame=0; toksame=0
while read -r h; do
  echo "#include <$h>" > t.cpp
  $CC -std=$STD -E -P t.cpp > oracle.cpp 2>/dev/null || continue   # not usable in this mode
  i=0
  while :; do
    run_ref > ref.full 2> err.txt; rc=$?
    q=$(sed -n 's/.*no answer recorded for \(.*\)$/\1/p' err.txt)
    [ -z "$q" ] || [ $i -ge 50 ] && break
    python3 -I ask.py one "$q" || break
    i=$((i+1))
  done
  n=$((n+1))
  if [ $rc -ne 0 ]; then echo "REJECTED $h: $(head -1 err.txt | sed 's|.*/||')"; continue; fi
  # phases 5 and 6: every token of the header must convert
  if run_tokens > ref.tok 2> tok.err; then
    if run_cxx_tokens > cxx.tok 2>/dev/null && cmp -s ref.tok cxx.tok; then toksame=$((toksame+1))
    else echo "CXX TOKENS DIFFER $h"; diff ref.tok cxx.tok | head -4; fi
  else echo "TOKENS $h: $(head -1 tok.err | cut -c1-160)"; fi
  # the C++ compiler must produce the same records as the reference
  if run_cxx > cxx.full 2>/dev/null && cmp -s ref.full cxx.full; then cxxsame=$((cxxsame+1))
  else echo "CXX DIFFERS $h"; diff ref.full cxx.full | head -4; fi
  strip < ref.full > ref.txt
  $REF lex-full --dialect $DIALECT oracle.cpp | strip > oracle.txt
  if cmp -s ref.txt oracle.txt; then same=$((same+1)); tokens=$((tokens + $(wc -l < ref.txt)))
  else echo "DIFFERS $h"; diff oracle.txt ref.txt | head -6; fi
done < ${HEADERS:-headers.txt}
echo "$CC -std=$STD: headers $n, reference identical to $CC $same, kijun identical to reference $cxxsame, tokens (phase 6) identical $toksame, tokens $tokens"
[ -n "$KEEP" ] && echo "kept $T" || rm -rf "$T"
[ $same -eq $n ] && [ $cxxsame -eq $n ] && [ $toksame -eq $n ]
