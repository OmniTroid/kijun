#!/bin/sh
# Runs every program with the C++ compiler's machine and with the Lean reference and
# requires the same outcome line and the same output. For ill-formed programs only the
# verdict is compared, and likewise for a construct not in the reference yet. The programs
# here run in the standard dialect; the catalogue's
# program probes (tests/deviations/*.sem.cpp) run in every dialect. Each comparison is made under
# both orders of the policy for the evaluations the draft leaves open (--order ltr, rtl); the
# programs that observe the policy's choice for the implicit assignment of a virtual base class
# subobject ([class.copy.assign]/12, vb-assign-*.cpp) also under its other choice, --vbase-assign once;
# the programs that throw or handle exceptions, a failed dynamic_cast to a reference type and a typeid of
# the null pointer value among the throws ([expr.dynamic.cast]/10, [expr.typeid]/3), also under the other
# choice of how far the stack is unwound before
# std::terminate ([except.handle]/7, /8), --terminate-unwind full; and the programs that observe when a parameter is
# destroyed ([expr.call]/7: param-end-*.cpp, temp-extend-aggregate-parameter*.cpp, and those that declare
# `// expect param-end exit:`) also under its other choice, --param-end exit; and the programs that declare a limit of
# constant evaluation (`// expect constexpr-depth N:`, `// expect constexpr-steps N:`, [implimits], S52) also under it.
cd "$(dirname "$0")"
REF=${REF:-$PWD/../../formal/.lake/build/bin/kijunref}
CXX=$PWD/../../build/kijun
T=$(mktemp -d)
n=0; bad=0
compare() {
  for o in ltr rtl; do compare1 "$1" "$2" "$o"; done
}
compare1() {
  a=$($REF run --dialect "$1" --order "$3" $4 "$2" 2>&1 >"$T/a.out"); b=$($CXX run --dialect "$1" --order "$3" $4 "$2" 2>&1 >"$T/b.out")
  n=$((n+1))
  case "$a" in
    ill-formed*) [ "${b%%:*}" = "ill-formed" ] || { bad=$((bad+1)); echo "DIFFERS $1 --order $3 $2: $a | $b"; } ;;
    "not in the reference yet"*) [ "${b%%:*}" = "not in the reference yet" ] || { bad=$((bad+1)); echo "DIFFERS $1 --order $3 $2: $a | $b"; } ;;
    *) { [ "$a" = "$b" ] && cmp -s "$T/a.out" "$T/b.out"; } || { bad=$((bad+1)); echo "DIFFERS $1 --order $3 $2: $a | $b"; } ;;
  esac
}
for f in *.cpp; do compare standard "$f"; done
for f in vb-assign-*.cpp; do
  for o in ltr rtl; do compare1 standard "$f" "$o" "--vbase-assign once"; done
done
for f in $(grep -l -e 'throw' -e 'catch' -e 'dynamic_cast<[^>]*&>' -e 'typeid' *.cpp); do
  for o in ltr rtl; do compare1 standard "$f" "$o" "--terminate-unwind full"; done
done
for f in $(ls param-end-*.cpp temp-extend-aggregate-parameter*.cpp; grep -l '^// expect param-end exit:' *.cpp) ; do
  echo "$f"
done | sort -u > "$T/pe"
for f in $(cat "$T/pe"); do
  for o in ltr rtl; do compare1 standard "$f" "$o" "--param-end exit"; done
done
for f in $(grep -l -e '^// expect constexpr-depth ' -e '^// expect constexpr-steps ' *.cpp); do
  for l in $(sed -n 's|^// expect constexpr-\([a-z]*\) \([0-9]*\):.*|\1=\2|p' "$f"); do
    for o in ltr rtl; do compare1 standard "$f" "$o" "--constexpr-${l%%=*} ${l#*=}"; done
  done
done
for f in ../deviations/*.sem.cpp; do
  for d in standard clang gcc msvc; do compare "$d" "$f"; done
done
rm -rf "$T"
echo "comparisons $n, disagreements $bad"
[ $bad -eq 0 ]
