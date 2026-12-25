// expect: ill-formed
// [expr.arith.conv]/1 through [expr.rel]/3 and [expr.cond]/7
enum E { A = 2 }; int main() { int r = 0; if (1.5 < A) r += 1; r += (true ? A : 0.5) * 4; return r; }
