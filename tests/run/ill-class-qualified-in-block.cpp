// expect: ill-formed
// [expr.prim.id.qual]/3: a class-specifier whose class-head-name has a nested-name-specifier
// inhabits a scope that contains the class it defines; a block scope contains no member of a class
// or a namespace
struct A { struct B; };
namespace N { struct C; }
int main() { struct ::A::B { int v; }; return 0; }
