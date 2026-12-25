// expect: exit 63
// [expr.call]/7: parameters are copy-initialized from the arguments, by the derived-to-base
// conversions ([conv.ptr]/3, [dcl.init.ref]/5) and copies from the base class subobject
// ([dcl.init.general]/16.6.2.1); [stmt.return]/2 likewise
struct A { int a = 1; int get() const { return a; } };
struct B : A {
  int b = 2;
  const A* asA() const { return this; }       // `this` converts to a pointer to the base
  const A& refA() const { return *this; }
};
struct C : B { int c = 3; };
int byPtr(const A* p) { return p->a; }
int byRef(const A& r) { return r.a; }
int byVal(A v) { v.a += 10; return v.a; }
A* first(B* p) { return p; }
const A& pass(const A& r) { return r; }
int main() {
  int r = 0;
  C c;
  c.a = 7;
  if (byPtr(&c) == 7 && byRef(c) == 7 && byVal(c) == 17 && c.a == 7) r += 1;
  if (first(&c) == c.asA() && &c.refA() == &pass(c)) r += 2;
  if (byRef(C()) == 1 && byVal(B()) == 11) r += 4;
  B* arr[2] = {&c, nullptr};
  A* p = arr[0];
  A* q = arr[1];
  if (p->get() == 7 && q == nullptr) r += 8;
  const C& rc = c;
  const A& ra = rc;
  if (ra.get() == 7 && static_cast<const C&>(ra).c == 3) r += 16;
  A& viaCast = (A&)c;
  viaCast.a = 9;
  if (c.get() == 9) r += 32;
  return r;
}
