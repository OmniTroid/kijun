// expect: not in the reference yet
// [dcl.align]: an alignment-specifier
struct alignas(8) S { int v = 1; };
int main() { S s; return s.v; }
