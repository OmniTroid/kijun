// expect: exit 0
// [namespace.udecl]/9, example (made to run): a using-declarator names the declarations that precede
// it, so f(char), declared in A after the namespace-scope using-declaration, is not named by it, and the
// one in bar, after it, names both
namespace A {
  int f(int) { return 1; }
}

using A::f;         // f is a synonym for A::f; that is, for A::f(int).
namespace A {
  int f(char) { return 2; }
}

int foo() {
  return f('a');    // calls f(int), even though f(char) exists.
}

int bar() {
  using A::f;       // f is a synonym for A::f; that is, for A::f(int) and A::f(char).
  return f('a');    // calls f(char)
}

int main() {
  if (foo() != 1) return 1;
  if (bar() != 2) return 2;
  return 0;
}
