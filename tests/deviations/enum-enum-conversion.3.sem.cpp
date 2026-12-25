// expect: ill-formed
// [expr.arith.conv]/1 through [expr.cond]/7
enum A { a = 3 }; enum B { b = 4 };
int main() { int r = a + b; if (a < b) r += 10; r += (true ? a : b); return r + sizeof(a + b); }
