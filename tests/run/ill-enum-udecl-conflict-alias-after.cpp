// expect: ill-formed
// [namespace.udecl]/10: a type alias declared after the using-enum-declaration
enum class E { a };
using enum E;
using a = int;
int main() {}
