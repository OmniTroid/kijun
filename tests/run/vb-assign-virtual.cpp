// expect: exit 0
// [class.copy.ctor]/15, [class.copy.assign]/12 with a polymorphic diamond: a copy records its own class
// as the dynamic type (`B b = d;` calls V::f through b's V), copying V once; assignment copies values,
// not dynamic types. Policy (--vbase-assign each, as Clang and GCC; MODEL.md 14): D's implicit
// assignment assigns V by A's and by B's; with --vbase-assign once, once.
extern "C" int putchar(int);
struct V { virtual char f() { return 'v'; } char x = 'x'; V& operator=(const V& o) { x = o.x; putchar('='); return *this; } };
struct A : virtual V { char f() override { return 'a'; } };
struct B : virtual V { };
struct D : A, B { char f() override { return 'd'; } };
int main() {
  D d; d.x = 'q';
  B b = d; V* pv = &b; putchar(pv->f()); putchar(b.x);
  A a = d; pv = &a; putchar(pv->f()); putchar(a.x);
  D e(d); pv = &e; putchar(pv->f()); putchar(e.x);
  putchar('|');
  D f; f = d; pv = &f; putchar(pv->f()); putchar(f.x);
  putchar('\n');
  return 0;
}
