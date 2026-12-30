// expect: exit 1
// [expr.new]/24, [dcl.init.general]/9 (S63): `new S()` value-initializes, zero-initializing first, so the default member
// initializer of b reads the zero of a
struct S { int a; int b = a + 1; };
int main() { S* p = new S(); int r = p->b; delete p; return r; }
