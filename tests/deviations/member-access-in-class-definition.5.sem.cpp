// expect: exit 8
// [expr.ref]/5, /7: `s.b` designates the bit-field `b` in the definition of S, here promoted to int
// ([conv.prom]/5) and converted to unsigned long in `s.b + 0ul` ([expr.arith.conv]/1)
struct S { unsigned b : 3; static S s; static const int n = sizeof(s.b + 0ul); };
int main() { return S::n; }
