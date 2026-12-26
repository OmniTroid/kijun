// expect: ill-formed
// [namespace.udecl]/14: every declaration a using-declarator names shall be accessible; A::p is private
class A { int p; };
class B : public A {
public:
  using A::p;
};
int main() { return 0; }
