// expect: exit 7
// [expr.prim.this], [class.mfct.non.static], [expr.const.core]/2: member functions called in a constant evaluation on
// `*this` from a constructor, on a member, and modifying the object through `this` (whose lifetime began within the
// evaluation); a const member function on a const object
struct C { int n; constexpr void add(int k) { n += k; } constexpr int get() const { return n; } };
struct S {
  C c; int w;
  constexpr int base() const { return 2; }
  constexpr S() : c{1}, w(base()) { this->c.add(w); bump(); }
  constexpr void bump() { c.add(1); }
};
constexpr int f() { S s; const S& r = s; return r.c.get() + r.w; }
static_assert(f() == 6);
constexpr S gs;
static_assert(gs.c.get() == 4);
int main() { return f() + 1; }
