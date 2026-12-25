// expect: ill-formed
// [expr.assign]/6: E1 op= E2 is E1 = E1 op E2
enum E { A = 3 }; int main() { double d = 0.5; d += A; return d * 2; }
