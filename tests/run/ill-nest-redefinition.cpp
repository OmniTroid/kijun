// expect: ill-formed
// [basic.def.odr]/2: a nested class defined twice
struct A { struct B; struct B { }; }; struct A::B { }; int main() { return 0; }
