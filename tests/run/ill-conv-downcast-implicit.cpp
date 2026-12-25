// expect: ill-formed
// [conv.ptr]/3: a pointer to a base class does not convert implicitly to a pointer to a derived class
struct B { int b; }; struct D : B { }; int main() { B b{}; D* p = &b; return p != nullptr; }
