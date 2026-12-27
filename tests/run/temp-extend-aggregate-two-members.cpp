// expect: exit 0
// [class.temporary]/6, /11: an aggregate with two reference members, one bound to a temporary and one to a variable;
// the temporaries are destroyed with the variable, the last created first (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T2 { const M& a; const M& b; };
int main() {
  {
    M x{5};
    T2 t{M{1}, x};
    T2 u{x, M{2}};
    T2 w{M{3}, M{4}};
    putchar('|');
    if (t.a.v != 1 || u.b.v != 2 || w.a.v + w.b.v != 7) return 1;
  }
  putchar('\n');
  return 0;
}
