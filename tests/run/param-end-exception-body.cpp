// expect: exit 1
// expect rtl: exit 2
// expect param-end exit: exit 1
// expect param-end exit rtl: exit 2
// [expr.call]/7, [except.ctor]/2: an exception leaving f's body destroys its automatic object (4), then the
// parameter (3) and the full-expression's temporary X (5) "in the reverse order of the completion of their
// construction": X first under --order ltr, where the second argument is initialized after the first, the parameter
// first under rtl. Under `itanium` the parameter is one of the full-expression's objects; under `--param-end exit`
// the exception ends f with the parameter, which rejoins the full-expression's temporaries where its initialization
// completed (S46, MODEL.md 14 [I]), so both choices give the same order.
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct P { int v; ~P() { mark(v); } };
struct X { int v; ~X() { mark(v); } };
struct L { ~L() { mark(4); } };
int f(P p, int) { L l; mark(1); if (p.v == 3) throw 0; return 0; }
int main() {
  try { f(P{3}, X{5}.v); } catch (int) { mark(2); }
  return s == 14532 ? 1 : s == 14352 ? 2 : 0;
}
