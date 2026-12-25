// expect: ill-formed
// [basic.lval]/9: the prvalue a call of a function returning an abstract class would be ([expr.call]/7)
struct S { virtual int f() = 0; };
S g();
int main() { g(); return 0; }
