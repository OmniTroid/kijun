// expect: exit 0
// [enum.udecl]/2 in a nested namespace: the enumerators found by unqualified lookup from an enclosing namespace's
// function through the qualified name and by qualified lookup in the namespace ([namespace.qual]/1)
enum class E { a = 1, b = 2 };
namespace N { namespace P { using enum E; } int g() { return (int)P::a; } }
int main() { return N::g() + (int)N::P::b == 3 ? 0 : 1; }
