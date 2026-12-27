// expect: exit 0
// [class.temporary]/6, its second note: "If a temporary object has a reference member initialized by another
// temporary object, lifetime extension applies recursively to such a member's initializer": `const S& s = S{1};`,
// both temporaries have the lifetime of `s`, the S destroyed before the int (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct S { const int& m; };
struct T { const M& m; ~T() { putchar('t'); } };
int main() {
  {
    const S& s = S{1};
    const T& r = T{M{2}};
    putchar('|');
    if (s.m != 1 || r.m.v != 2) return 1;
  }
  putchar('\n');
  return 0;
}
