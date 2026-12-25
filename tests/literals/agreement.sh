#!/bin/sh
# Converts every literal case with the C++ compiler and with the Lean reference, in every
# dialect, and requires identical descriptions and identical accept/reject.
cd "$(dirname "$0")"
REF=${REF:-$PWD/../../formal/.lake/build/bin/kijunref}
CXX=$PWD/../../build/kijun
T=$(mktemp -d)
n=0; bad=0
grep -v '^#' cases.txt | grep -v '^$' | sed 's/^!*[a-z0-9-]*: //' > "$T/cases"
while IFS= read -r lit; do
  printf '%s\n' "$lit" > "$T/c.cpp"
  for d in standard clang gcc msvc; do
    $REF tokens --dialect $d "$T/c.cpp" > "$T/a" 2>/dev/null; ra=$?
    $CXX tokens --dialect $d "$T/c.cpp" > "$T/b" 2>/dev/null; rb=$?
    n=$((n+1))
    if [ $ra -ne $rb ] || ! cmp -s "$T/a" "$T/b"; then
      bad=$((bad+1)); echo "DIFFERS $lit in $d (exit $ra vs $rb)"; diff "$T/a" "$T/b" | head -3
    fi
  done
done < "$T/cases"
echo "comparisons $n, disagreements $bad"
rm -rf "$T"
[ $bad -eq 0 ]
