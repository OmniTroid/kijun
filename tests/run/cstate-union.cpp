// expect: exit 0
// [class.union.general]/5, [basic.life]/2: the active member of a union changes by assignment, each new
// member object within its lifetime when created; a member with a constructor that a mem-initializer
// initializes is constructed before use (MODEL.md 9.1: a new member's states are its own)
struct P { int x; int get() const { return x; } };
struct Q { int y; int get() const { return y + 1; } };
union U { P p; Q q; };
struct M { int m; M(int k) : m(k) {} int get() const { return m; } };
union W { M m; int i; W() : m(7) {} };
int main() {
  U u;
  u.p = P{3};
  int r = u.p.get();
  u.q = Q{4};
  r = r * 10 + u.q.get();
  u.p = P{5};
  r = r * 10 + u.p.get();
  W w;
  r = r * 10 + w.m.get();
  w.i = 2;
  r = r * 10 + w.i;
  return r == 35572 ? 0 : 1;
}
