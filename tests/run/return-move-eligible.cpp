// expect: exit 3
// [expr.prim.id.unqual]/15: move-eligible id-expressions in return statements: a local bound by a reference to const
// (an xvalue binds directly, [dcl.init.ref]/5.3; the result is dangling and never read), a class copied from the xvalue
// by a copy constructor taking `const S&`; not move-eligible: a block variable with static storage duration, a member,
// a reference
struct S { int v; S(int x) : v(x) {} S(const S& o) : v(o.v) {} };
const int& dangling() { int x = 1; return x; }
S copy() { S s(1); return s; }
int& counter() { static int n = 1; return n; }
struct T { int m; };
int& member(T& t) { return t.m; }
int& through(int& r) { return r; }
int main() {
  dangling();
  T t{1};
  return copy().v + counter() + (member(t) == 1) - (through(t.m) != 1) ;
}
