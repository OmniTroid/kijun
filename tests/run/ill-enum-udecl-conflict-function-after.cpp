// expect: ill-formed
// [namespace.udecl]/10: a function declared after the using-enum-declaration
enum class E { a };
using enum E;
int a();
int main() {}
