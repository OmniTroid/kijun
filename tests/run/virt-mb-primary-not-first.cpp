// expect: exit 0
// [class.virtual]/2, Itanium C++ ABI 2.4 (policy): the primary base of C is A, its first dynamic base,
// at offset 0 though declared second; C's overrider is called through a pointer to A
struct A { virtual int f() { return 1; } };
struct B { int b; };
struct C : B, A { int f() override { return 2; } };
int main() { C c; A* pa = &c; return pa->f() - 2; }
