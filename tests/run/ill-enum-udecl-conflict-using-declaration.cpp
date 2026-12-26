// expect: ill-formed
// [namespace.udecl]/10, second sentence: a variable named by a using-declaration and an enumerator named by a
// using-enum-declaration of one scope
namespace N { int a; }
enum class E { a };
using N::a;
using enum E;
int main() {}
