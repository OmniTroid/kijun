// expect: exit 0
// [dcl.ref]/6 (its note: the object designated by the glvalue a reference is bound to can be outside its lifetime),
// [expr.call]/15, [stmt.return]/6: a reference result designating a local of a function whose call has ended may be
// bound, discarded and passed on; only an access is undefined ([basic.life]/8; MODEL.md 9.1 [I]: the draft makes none
// of these undefined once the storage has ended either)
struct B { int b; };
struct D : B { int d; };
int& f() { int x = 1; int& q = x; return q; }
D& h() { D y{}; D& q = y; return q; }
int& g(int& z) { return z; }
int main() {
  int& r = f();
  f();
  (void)f();
  int& r2 = g(f());
  B& rb = h();
  D& rd = h();
  (void)r; (void)r2; (void)rb; (void)rd;
  return 0;
}
