// expect: exit 21
// [namespace.udecl]/8, [namespace.udecl]/11, [class.member.lookup]/3: calls from inside and outside the class and from a further derived class
// find D's own functions; the hidden ones are named by neither using-declarator
struct A { int f(int) { return 1; } int f(char) { return 2; } };
struct B : A {};
struct D : B { using A::f; int f(int) { return 7; } using B::f; int f(char) { return 3; }
               int g() { return f(0) + f('a'); } };
struct E : D { int h() { return f(0); } };
int main() { D d; E e; return d.g() + d.f('a') + e.h() + e.f(0) - 7 + 1; }
