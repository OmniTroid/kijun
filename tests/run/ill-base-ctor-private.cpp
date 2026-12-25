// expect: ill-formed
// [class.access.base]/5: a constructor of the derived class calls a private constructor of the base
class A { int a; A(int v) : a(v) {} public: A() : a(0) {} }; struct B : A { B() : A(1) {} }; int main() { B b; return 0; }
