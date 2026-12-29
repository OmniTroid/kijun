// expect: exit 7
// [class.union.general]/2, [class.virtual]/2, [expr.call]/2 (S60): a union member of a polymorphic class, constructed by a
// mem-initializer and called virtually through the member; another member then becomes active
struct P { virtual int f() const { return 4; } };
struct Q : P { int f() const override { return 3; } };
union U { Q q; int i; U() : q() {} ~U() {} };
int main() {
  U u;
  const P& p = u.q;
  int a = p.f() + u.q.f();
  u.i = 1;
  return a + u.i;
}
