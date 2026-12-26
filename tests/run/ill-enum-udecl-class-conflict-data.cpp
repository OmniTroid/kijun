// expect: ill-formed
// [namespace.udecl]/10 in a class: a data member and the enumerator of its name a using-enum-declaration names
// later
enum class E { a };
struct S { int a; using enum E; };
int main() {}
