// expect: exit 0
// [namespace.udecl]/11, /14: the private B::f(char) corresponds, as a member of D, to D::f(char), so the
// set the using-declarator names leaves it out, and every declaration it names, B::f(int), is accessible
class B {
public:
  int f(int) { return 1; }
private:
  int f(char) { return 2; }
};
class D : public B {
public:
  using B::f;
  int f(char) { return 3; }
};
int main() {
  D d;
  return d.f(0) == 1 && d.f('a') == 3 ? 0 : 1;
}
