// expect: exit 9
// [expr.throw]/2: the exception object is copy-initialized from an lvalue operand, by the copy
// constructor; a handler by reference refers to it, so a change through it is not seen in the original.
extern "C" int putchar(int);
struct S { int k = 3; S() {} S(const S& o) : k(o.k + 1) { putchar('c'); } ~S() { putchar('d'); } };
S g;
void f(const S& r) { throw r; }
int main() { int r = 0; try { f(g); } catch (S& s) { s.k = 7; r = s.k + (s.k != g.k); } putchar('|'); return r + g.k - 2; }
