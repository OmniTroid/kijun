#!/bin/sh
# Lexes every file under clang's header search list with the C++ lexer and with the
# Lean reference, and requires identical tokens (kind, flags, line, spelling) and identical accept/reject.
cd "$(dirname "$0")"
REF=${REF:-$PWD/../../formal/.lake/build/bin/kijunref}
CXX=$PWD/../../build/kijun
T=$(mktemp -d)
clang++ -E -v -x c++ /dev/null 2>&1 |
  sed -n '/#include <...> search starts here/,/End of search list/p' |
  grep '^ ' | grep -v 'framework directory' | sed 's/^ //' > "$T/dirs"
n=0; bad=0
while read -r d; do
  find "$d" -type f 2>/dev/null
done < "$T/dirs" > "$T/files"
ls "$PWD"/*.cpp "$PWD"/*.expected >> "$T/files"
ls "$PWD"/../deviations/*.cpp >> "$T/files"
while read -r f; do
  for d in standard clang; do
    $REF lex-full --dialect $d "$f" > "$T/a" 2>/dev/null; ra=$?
    $CXX lex-full --dialect $d "$f" > "$T/b" 2>/dev/null; rb=$?
    n=$((n+1))
    if [ $ra -ne $rb ] || ! cmp -s "$T/a" "$T/b"; then bad=$((bad+1)); echo "DIFFERS $f in $d (exit $ra vs $rb)"; fi
  done
done < "$T/files"
echo "comparisons $n, disagreements $bad"
rm -rf "$T"
[ $bad -eq 0 ]
