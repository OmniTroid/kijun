// expect: exit 16
// [dcl.align]/4: the strictest of the alignment-specifiers of a class-head
struct alignas(16) alignas(4) S { char c; };
int main() { return alignof(S); }
