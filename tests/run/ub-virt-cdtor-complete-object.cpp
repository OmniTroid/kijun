// expect: undefined
// [class.cdtor]/4: during the construction of the A subobject, a virtual call through a class member
// access whose object expression refers to the complete object of class B, not to the A subobject
struct B;
struct A { virtual int f() { return 1; } A(B* p); };
struct B : A { int f() override { return 2; } B() : A(this) {} };
A::A(B* p) { p->f(); }
int main() { B b; return 0; }
