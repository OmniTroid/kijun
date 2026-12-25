// expect: ill-formed
// [class.access.base]/5, [class.pre]/2: the injected-class-name of a private base is inaccessible in a class derived from the derived class
struct B { int b = 1; }; struct D : private B { }; struct E : D { B* p = nullptr; }; int main() { E e; return e.p == nullptr; }
