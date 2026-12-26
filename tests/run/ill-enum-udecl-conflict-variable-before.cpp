// expect: ill-formed
// [namespace.udecl]/10: the using-enum-declaration names an enumerator that conflicts with an earlier variable
enum class E { a };
void f() { int a; using enum E; }
int main() {}
