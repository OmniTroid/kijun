// expect: ill-formed
// [class.access.general]/1: a private nested class in a nested-name-specifier
class A { struct B { static const int k = 1; }; }; int main() { return A::B::k; }
