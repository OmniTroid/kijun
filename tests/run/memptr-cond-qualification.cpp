// expect: exit 3
// [expr.cond]/7.4, [expr.type]/3: pointers to members of one class of types `int S::*` and `const int
// S::*` have the composite pointer type `const int S::*`, qualification-combined ([conv.qual]/3)
// (before S18 the reference called the program ill-formed)
struct S { int a; int b; };
int main() {
  S s{1, 2};
  int S::* p = &S::a;
  const int S::* q = &S::b;
  return s.*(true ? p : q) + s.*(false ? p : q);
}
