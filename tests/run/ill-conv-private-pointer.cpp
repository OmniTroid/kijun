// expect: ill-formed
// [conv.ptr]/3: a pointer to a derived class does not convert implicitly to a pointer to an inaccessible base
struct B { int b; }; class D : B { }; int main() { D d; B* p = &d; return p != nullptr; }
