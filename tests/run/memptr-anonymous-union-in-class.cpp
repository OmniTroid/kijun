// expect: exit 0
// [expr.unary.op]/3: `&S::b` for a member of an anonymous union member in the member-specification
// of S, which asks for no complete class; [class.static.data]/4: an inline static data member so
// initialized is constant-initialized ([basic.start.static]/2), so `r`, dynamically initialized
// before it, reads it; [expr.eq]/5: `&S::a == &S::b`, both formed in the class, are equal, and
// `&S::a == &S::x` unequal (in a constant expression, Clang gets the first wrong: catalogue,
// memptr-union-equal-constant)
struct S;
int read();
int r = read();
struct S {
  union { int a; int b; };
  int x;
  static inline int S::* p = &S::b;
  static bool same() { return eq(&S::a, &S::b); }
  static bool other() { return eq(&S::a, &S::x); }
  static bool eq(int S::* p, int S::* q) { return p == q; }
  int via() { int S::* q = &S::a; return this->*q; }
};
int read() { S s; s.b = 4; return S::p ? s.*S::p : 9; }
int main() {
  S s;
  s.a = 3;
  if (r != 4) return 1;
  if (!S::same() || S::other()) return 2;
  if (s.via() != 3) return 3;
  s.b = 5;
  if (s.*S::p != 5) return 4;
  return 0;
}
