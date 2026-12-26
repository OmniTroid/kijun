// expect: exit 0
// [namespace.udecl]/11, /14: as using-declarator-hidden-inaccessible, with D::f(char) declared before the
// using-declarator
class B {
public:
  int f(int) { return 1; }
private:
  int f(char) { return 2; }
};
class D : public B {
public:
  int f(char) { return 3; }
  using B::f;
};
int main() {
  D d;
  return d.f(0) == 1 && d.f('a') == 3 ? 0 : 1;
}
