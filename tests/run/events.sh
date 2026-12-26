#!/bin/sh
# Compares the event log of phase 7 (MODEL.md 2.1; schema/events.schema) of the C++ compiler with
# the Lean reference's on every program here and on the catalogue's program probes: for a program
# both translate, the logs must be the same line for line (each implementation prints its log with
# the printer generated from the schema); otherwise both must fail. Then runs every program with
# the C++ compiler's --check-reuse, which remembers each classification of a name with what it
# read, and requires that each one reused at a later point, where no event since answers those
# reads, gives the same answer (Memo.valid in formal/Cxx/Sema/Lookup.lean, which
# formal/Formal/Lookup.lean proves sufficient); the totals show that reuse and invalidation both
# happen.
cd "$(dirname "$0")"
REF=${REF:-$PWD/../../formal/.lake/build/bin/kijunref}
CXX=$PWD/../../build/kijun
T=$(mktemp -d)
n=0; bad=0; logs=0
for f in *.cpp ../deviations/*.sem.cpp; do
  n=$((n+1))
  $REF events "$f" >"$T/a" 2>"$T/ae"; ra=$?
  $CXX events "$f" >"$T/b" 2>"$T/be"; rb=$?
  if [ $ra -eq 0 ] && [ $rb -eq 0 ]; then
    logs=$((logs+1))
    cmp -s "$T/a" "$T/b" || { bad=$((bad+1)); echo "LOGS DIFFER $f"; diff "$T/a" "$T/b" | head -5; }
  elif [ $ra -eq 0 ] || [ $rb -eq 0 ]; then
    bad=$((bad+1)); echo "DIFFERS $f: $(cat "$T/ae") | $(cat "$T/be")"
  fi
done
echo "programs $n, logs compared $logs, differences $bad"
asked=0; reused=0; inval=0; mism=0
for f in *.cpp; do
  out=$($CXX run --check-reuse "$f" 2>&1 >/dev/null)
  line=$(echo "$out" | grep '^reuse:' | tr -d ,)
  # phases 1 to 4 stopped at a header of the library not provided yet (MODEL.md 12): nothing was classified
  case "$out" in "not in the reference yet: "*"#include <"*) [ -z "$line" ] && continue;; esac
  set -- $line
  [ -n "$line" ] || { mism=$((mism+1)); echo "NO REPORT $f"; continue; }
  asked=$((asked+$3)); reused=$((reused+$5)); inval=$((inval+$7)); m=$9
  [ "$m" -eq 0 ] || { mism=$((mism+m)); echo "MISMATCH $f: $line"; }
done
echo "classifications $asked, reused $reused, invalidated $inval, mismatches $mism"
rm -rf "$T"
[ $bad -eq 0 ] && [ $mism -eq 0 ] && [ $reused -gt 0 ] && [ $inval -gt 0 ]
