// expect: not in the reference yet
// [class.virtual]/2: a polymorphic class with more than one base class: final overriders per base
// class subobject and a virtual table pointer for a secondary base are not in the reference yet
struct A { virtual int f() { return 1; } };
struct B { int b; };
struct C : B, A { int f() override { return 2; } };
int main() { C c; A* pa = &c; return pa->f() - 2; }
