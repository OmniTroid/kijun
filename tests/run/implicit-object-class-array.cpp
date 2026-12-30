// expect: exit 0
// [intro.object]/13, [expr.add]/4 (S68): an array of an aggregate class implicitly created in storage operator new returned for
// three of them, through subscripts and pointer arithmetic
struct S { int a, b; };
int main() {
  S* s = static_cast<S*>(operator new(3 * sizeof(S)));
  for (int i = 0; i < 3; ++i) { s[i].a = i; s[i].b = 2 * i; }
  int r = s[2].b + (s + 1)->a;
  operator delete(s);
  return r - 5;
}
