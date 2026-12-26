// expect: exit 0
// [namespace.udecl]/16, [class.access.general]/4: access control is applied to the using-declarator: the
// protected B::f made public by D's, and only to the function selected, so E's public f(double) is
// callable though D's using-declarator naming B::f(int) is private
class B {
protected:
  int f(int) { return 1; }
public:
  int g(int) { return 2; }
};
class D : public B {
public:
  using B::f;
};
class E : public B {
public:
  int f(double) { return 3; }
private:
  using B::f;
};
int main() {
  D d;
  E e;
  if (d.f(0) != 1 || e.f(0.5) != 3) return 1;
  return 0;
}
