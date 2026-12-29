// expect: exit 7
// [class.union.anon]/4, [class.dtor]/7, /8, /13 (S60): a class with an anonymous union member whose variant member has a
// user-provided destructor; the class's user-provided destructor destroys no variant member and no anonymous union member
extern "C" int putchar(int);
struct S { S() : v(7) { putchar('S'); } ~S() { putchar('~'); } int v; };
struct X { union { S s; int i; }; int k; X() : s(), k(1) {} ~X() { putchar('x'); } };
int main() {
  int r;
  {
    X x;
    r = x.s.v;
    x.i = 2;
    r = r * 10 + x.i + x.k;
  }
  return r == 73 ? 7 : 1;
}
