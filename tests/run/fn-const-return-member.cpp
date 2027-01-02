// expect: exit 4
// [dcl.fct]/1, [class.static.mfct] (S93): the address of a static member function returning `const int`, and a member
// function returning one
struct S { const int f(int x) { return x; } static const int s(int x) { return x + 1; } };
int main() { const int (*p)(int) = S::s; S t; return p(1) + t.f(2); }
