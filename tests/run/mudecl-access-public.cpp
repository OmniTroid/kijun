// expect: exit 0
// [namespace.udecl]/16, [class.access.base]/5: the using-declaration has the access of its
// member-declaration, so g, protected in A, is public as a member of B
class A {
protected:
  int g = 4;
};
class B : public A {
public:
  using A::g;
};
int main() {
  B b;
  b.g = b.g + 1;
  return b.g == 5 ? 0 : 1;
}
