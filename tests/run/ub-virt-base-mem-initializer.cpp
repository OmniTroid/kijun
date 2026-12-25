// expect: undefined
// [class.base.init]/18: a member function, here virtual, called from a ctor-initializer before the
// mem-initializers for base classes have completed
struct A { A(int) {} virtual int f() { return 1; } };
struct B : A { int f() override { return 2; } B() : A(f()) {} };
int main() { B b; return 0; }
