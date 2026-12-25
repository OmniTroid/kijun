// expect: ill-formed
// [class.pre]/3: a class-specifier with a nested-name-specifier does not inhabit a class scope
struct A { struct B; struct A::B { }; }; int main() { return 0; }
