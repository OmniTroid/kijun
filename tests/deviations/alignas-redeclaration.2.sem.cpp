// expect: ill-formed
// [dcl.align]/6: if any declaration has an alignment-specifier, every defining declaration specifies an equivalent alignment
struct alignas(8) S;
struct S { int v; };
int main() { return 0; }
