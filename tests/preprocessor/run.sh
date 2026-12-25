#!/bin/sh
# Runs every test through kijunref and compares with the expected tokens and with clang -E.
cd "$(dirname "$0")"
REF=../../formal/.lake/build/bin/kijunref
T=$(mktemp -d)
pass=0; fail=0; clangdiff=0
for f in *.cpp; do
  case $f in
  *.fail.cpp)
    if $REF pp-tokens "$f" >/dev/null 2>"$T/err"; then echo "FAIL $f: accepted"; fail=$((fail+1))
    else pass=$((pass+1)); fi
    clang++ -std=c++2c -E -P -Werror -pedantic-errors "$f" >/dev/null 2>&1 && { echo "NOTE $f: clang accepts"; clangdiff=$((clangdiff+1)); }
    ;;
  *)
    b=${f%.cpp}
    if ! $REF pp-tokens "$f" >"$T/got" 2>"$T/err"; then echo "FAIL $f: $(cat "$T/err")"; fail=$((fail+1)); continue; fi
    $REF lex "$b.expected" >"$T/want"
    if cmp -s "$T/got" "$T/want"; then pass=$((pass+1)); else echo "FAIL $f"; diff "$T/want" "$T/got" | head -8; fail=$((fail+1)); fi
    clang++ -std=c++2c -E -P "$f" >"$T/clang.cpp" 2>/dev/null
    $REF lex "$T/clang.cpp" >"$T/clang"
    cmp -s "$T/got" "$T/clang" || { echo "NOTE $f: differs from clang"; diff "$T/clang" "$T/got" | head -6; clangdiff=$((clangdiff+1)); }
    ;;
  esac
done
echo "passed $pass, failed $fail, clang differences $clangdiff"
[ $fail -eq 0 ]
