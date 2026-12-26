// expect: ill-formed
// [namespace.udecl]/16, [class.access.general]/4: access control is applied to the using-declarator:
// x, public in A, is private as a member of B
struct A { int x; };
struct B : A {
private:
  using A::x;
};
int main() {
  B b;
  b.x = 1;
  return 0;
}
