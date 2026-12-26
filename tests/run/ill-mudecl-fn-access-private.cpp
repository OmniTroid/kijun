// expect: ill-formed
// [namespace.udecl]/16, [class.access.general]/4: access control is applied to the using-declarator through
// which overload resolution's selected function was found: E's private one for B::f(int)
class B {
public:
  int f(int) { return 1; }
};
class E : public B {
public:
  int f(double) { return 3; }
private:
  using B::f;
};
int main() {
  E e;
  return e.f(0);
}
