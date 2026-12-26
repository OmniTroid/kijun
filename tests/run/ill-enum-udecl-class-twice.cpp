// expect: ill-formed
// [namespace.udecl]/8: two using-enum-declarations of one enumeration in a class: each enumerator named by two
// using-declarators of one class scope
enum class E { a = 1 };
struct S { using enum E; using enum E; };
int main() {}
