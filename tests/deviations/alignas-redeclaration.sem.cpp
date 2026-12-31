// expect: ill-formed
// [dcl.align]/6: a non-defining declaration of a class defined with an alignment-specifier specifies an equivalent alignment or none
struct alignas(8) S { int v; };
struct alignas(16) S;
int main() { return 0; }
