// expect: ill-formed
// [namespace.udecl]/10: a type alias and an enumerator of one name ([basic.scope.scope]/4)
enum class E { a };
using a = int;
using enum E;
int main() {}
