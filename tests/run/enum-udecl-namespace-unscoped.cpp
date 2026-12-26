// expect: exit 0
// [enum.udecl]/1, /2: an unscoped enumeration of another namespace, designated by a qualified
// using-enum-declarator ([basic.lookup.qual]); its enumerators named in the global scope
namespace M { enum E { a = 1, b = 2 }; }
using enum M::E;
int main() { return a + b == 3 ? 0 : 1; }
