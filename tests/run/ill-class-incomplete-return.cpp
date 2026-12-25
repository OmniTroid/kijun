// expect: ill-formed
// [expr.call]/15: a call whose prvalue result has an incomplete type
struct S; S f(); int main() { f(); return 0; }
