// expect: ill-formed
// [namespace.udecl]/14, /16: A::f(char) is private, so using A::f, which names it, is ill-formed
class A {
private:
    void f(char);
public:
    void f(int);
protected:
    void g();
};
class B : public A {
  using A::f;       // error: A::f(char) is inaccessible
public:
  using A::g;       // B::g is a public synonym for A::g
};
int main() { return 0; }
