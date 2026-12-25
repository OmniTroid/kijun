// expect: exit 0
// [expr.eq]/5: two pointers to (possibly different) members of the same union compare equal; the
// null member pointer value only equals itself; [expr.cond]/7 and [conv.mem]/1 with a null pointer
// constant; a member of an anonymous union member of a union is a member of that union too. The
// comparisons are of values passed to functions, which Clang does not fold: its constant evaluation
// gets them wrong (catalogue, memptr-union-equal-constant)
union U { int a; int b; char c; };
union V { union { int p; int q; }; int r; };
bool eq(int U::* x, int U::* y) { return x == y; }
bool ne(int U::* x, int U::* y) { return x != y; }
bool eqV(int V::* x, int V::* y) { return x == y; }
bool null(int U::* x) { return x == nullptr; }
bool nonzero(int U::* x) { return x != 0; }
bool truth(int U::* x) { return x ? true : false; }
int main() {
  int U::* n = 0;
  if (!eq(&U::a, &U::b) || ne(&U::a, &U::b) || !eq(&U::a, &U::a)) return 1;
  if (eq(n, &U::a) || eq(&U::b, n) || !eq(n, nullptr) || !ne(&U::a, n)) return 2;
  if (!null(n) || null(&U::a) || nonzero(n) || !nonzero(&U::b) || truth(n) || !truth(&U::a)) return 3;
  if (!eqV(&V::p, &V::q) || !eqV(&V::q, &V::r)) return 4;
  U u;
  u.b = 5;
  int U::* pb = &U::b;
  return u.*pb == 5 ? 0 : 5;
}
