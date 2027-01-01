// expect: not in the reference yet
// [class.bit]/1 (S82; DESIGN.md component 1's policy limit): a bit-field of width 128 or more, whose Itanium C++ ABI T' would be a
// 128-bit integer type: Clang 21 on x86-64 Linux aligns `long l : 128` to 8 (sizeof 24 with a char after it), GCC 16 and Clang on
// arm64 Darwin to 16 (sizeof 32)
struct S { long l : 128; char z; };
int main() { return sizeof(S) == 24 ? 0 : 1; }
