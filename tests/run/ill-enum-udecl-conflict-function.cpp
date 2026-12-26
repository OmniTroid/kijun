// expect: ill-formed
// [namespace.udecl]/10: an enumerator and a function of one name in one scope
enum class E { a };
int a();
using enum E;
int main() {}
