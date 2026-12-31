// expect: ill-formed
// [dcl.align]/2, [basic.align]/4 (S77): every alignment value is a non-negative integral power of two
struct alignas(12) S { int v; };
int main() { return 0; }
