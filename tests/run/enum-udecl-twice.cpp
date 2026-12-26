// expect: exit 0
// [namespace.udecl]/10: two using-enum-declarations of one enumeration in one namespace or block scope name the
// same enumerators: no conflict (one entity, [basic.scope.scope]/6)
enum class E { a = 1 };
using enum E;
using enum E;
namespace N { using enum E; using enum E; }
int main() { using enum E; using enum E; return (int)a + (int)N::a == 2 ? 0 : 1; }
