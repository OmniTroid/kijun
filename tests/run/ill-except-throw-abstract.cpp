// expect: ill-formed
// [except.throw]/3: the exception object would have an abstract class type.
struct A { virtual void f() = 0; };
struct D : A { void f() {} };
A& r() { static D d; return d; }
int main() { throw r(); }
