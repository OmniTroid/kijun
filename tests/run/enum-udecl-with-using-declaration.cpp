// expect: exit 0
// [namespace.udecl]/10: a using-enum-declaration and a using-declaration naming one enumerator, in either order,
// at namespace and block scope
enum class E { a = 1 };
using enum E;
using E::a;
int main() { using E::a; using enum E; return (int)a == 1 ? 0 : 1; }
