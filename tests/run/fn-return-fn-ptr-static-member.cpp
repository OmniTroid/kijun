// expect: exit 9
// [dcl.fct]/1 (S93): a static member function returning a pointer to function, defined in its class
int g(int x) { return x + 1; }
struct S { static int (*h())(int) { return g; } };
int main() { return S::h()(8); }
