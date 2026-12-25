// expect: ill-formed
// [class.pre]/3: the class defined is declared in the class the nested-name-specifier designates
struct A { }; struct A::B { }; int main() { return 0; }
