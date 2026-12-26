// expect: exit 0
// [namespace.udecl]/3: the nested-name-specifier names an indirect base class A of C
struct A { int a = 1; };
struct B : A { int a = 2; };
struct C : B {
  using A::a;
};
int main() {
  C c;
  if (c.a != 1) return 1;
  c.a = 5;
  return c.A::a == 5 && c.B::a == 2 ? 0 : 2;
}
