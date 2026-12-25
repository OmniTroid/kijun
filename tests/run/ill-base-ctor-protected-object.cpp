// expect: ill-formed
// [class.protected]/1 ([I]): a protected constructor of the base class constructs a complete object in a member of the derived class
struct A { protected: A() {} }; struct B : A { void f() { A a; } }; int main() { B b; b.f(); return 0; }
