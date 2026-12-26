// expect: ill-formed
// [namespace.udecl]/2, note: a using-declarator that names an unscoped enumeration does not bind the
// names of its enumerators, so `a` is not declared here
namespace N { enum E { a = 1 }; }
using N::E;
int main() { return a; }
