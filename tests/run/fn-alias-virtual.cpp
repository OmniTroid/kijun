// expect: exit 11
// [dcl.fct]/19, [class.virtual]/2 (S93): a virtual member function declared through a typedef-name of function type,
// overridden by a spelled declaration
typedef int F(int);
struct B { virtual F f; };
int B::f(int x) { return x; }
struct D : B { int f(int x) override { return x + 10; } };
int main() { D d; B& b = d; return b.f(1); }
