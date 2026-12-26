// expect: ill-formed
// [basic.lookup.argdep]/4: the associated namespace of a class is its innermost enclosing namespace,
// A::B, not A: A::f is not found
namespace A {
  namespace B { struct S { }; }
  int f(B::S) { return 1; }
}
int main() { A::B::S s; return f(s); }
