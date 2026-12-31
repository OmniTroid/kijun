// expect: ill-formed
// [basic.scope.pdecl]/3, [dcl.align]/3 (S77): the locus of the class name is after it, so the class-head's alignment-specifier
// before it does not find it
struct alignas(S) S { int v; };
int main() { return 0; }
