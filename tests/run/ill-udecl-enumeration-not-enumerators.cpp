// expect: ill-formed
// [namespace.udecl]/2, note: a using-declarator naming an enumeration does not bind the names of its enumerators,
// unlike a using-enum-declaration
namespace N { enum class E { x = 3 }; }
using N::E;
int main() { return (int)x; }
