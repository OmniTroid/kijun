#!/bin/sh
# Preprocesses every test and deviation probe with the C++ compiler and with the Lean
# reference, in every dialect, and requires identical token records and identical
# accept/reject.
cd "$(dirname "$0")"
REF=${REF:-$PWD/../../formal/.lake/build/bin/kijunref}
CXX=$PWD/../../build/kijun
T=$(mktemp -d)
n=0; bad=0
for f in "$PWD"/*.cpp "$PWD"/../deviations/*.cpp; do
  case $f in *.tu.cpp) continue;; esac
  for d in standard clang gcc msvc; do
    dir=$(dirname "$f")
    (cd "$dir" && $REF pp-full --dialect $d --answers ../deviations/answers.txt "$(basename "$f")") > "$T/a" 2>/dev/null; ra=$?
    (cd "$dir" && $CXX pp-full --dialect $d --answers ../deviations/answers.txt "$(basename "$f")") > "$T/b" 2>/dev/null; rb=$?
    n=$((n+1))
    if [ $ra -ne $rb ] || ! cmp -s "$T/a" "$T/b"; then
      bad=$((bad+1)); echo "DIFFERS $(basename "$f") in $d (exit $ra vs $rb)"; diff "$T/a" "$T/b" | head -4
    fi
  done
done
echo "comparisons $n, disagreements $bad"
rm -rf "$T"
[ $bad -eq 0 ]
