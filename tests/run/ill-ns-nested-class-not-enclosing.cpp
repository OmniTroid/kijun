// expect: ill-formed
// [expr.prim.id.qual]/3: a class-specifier whose class-head-name is qualified inhabits a scope that
// contains the class it defines; M does not contain N::A::B
namespace N { struct A { struct B; }; }
namespace M { struct N::A::B { int v; }; }
int main() { return 0; }
