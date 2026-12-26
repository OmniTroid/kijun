// expect: ill-formed
// [namespace.udecl]/8, [enum.udecl]/2: the using-enum-declaration and the using-declarator of the class name
// E::a, by two using-declarators of one class scope
enum class E { a = 1 };
struct S { using enum E; using E::a; };
int main() {}
