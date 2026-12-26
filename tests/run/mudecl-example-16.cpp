// expect: exit 0
// [namespace.udecl]/16: B::g is a public synonym for the protected A::g
class A {
public:
  int f(int) { return 1; }
protected:
  int g() { return 2; }
};
class B : public A {
public:
  using A::g;
};
int main() {
  B b;
  return b.g() == 2 && b.f(0) == 1 ? 0 : 1;
}
