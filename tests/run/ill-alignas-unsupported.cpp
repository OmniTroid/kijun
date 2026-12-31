// expect: ill-formed
// [dcl.align]/2, [basic.align]/9 (S77): an extended alignment the implementation does not support (DESIGN.md component 1: at
// most 2^28; Clang 21 supports at most 2^32, GCC 16 2^28)
struct alignas(1ull << 33) S { char c; };
int main() { return 0; }
