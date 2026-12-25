// expect: exit 1
// [expr.cond]/5, [conv.prom]/1, /5: a conditional of bit-fields of width 8 is a bit-field, whose value promotes to int
struct S { unsigned u : 8; } s; bool b = true; int main() { return (b ? s.u : s.u) - 5 < 0; }
