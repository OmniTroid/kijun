// expect: exit 0
// [enum.udecl]/2 with [namespace.qual]/1: qualified lookup in a namespace finds the enumerators its
// using-enum-declaration names, replacing its using-declarators ([basic.lookup.general]/3)
enum class E { a = 5 };
namespace N { using enum E; }
int main() { return (int)N::a == 5 ? 0 : 1; }
