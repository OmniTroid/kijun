// expect: exit 0
// [dcl.init.list]/3.10, [class.temporary]/6: a reference member of class type initialized from a braced-init-list of a
// type it is not reference-related to: a temporary copy-list-initialized from the list and bound (before S44 the one
// element was bound, called ill-formed, a bug), which persists with the variable
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct W { const T0& w; };
struct E { int a, b; };
struct F { const E& e; };
int main() {
  {
    W x{{M{1}}};
    F f{{2, 3}};
    putchar('|');
    if (x.w.m.v != 1 || f.e.a + f.e.b != 5) return 1;
  }
  putchar('\n');
  return 0;
}
