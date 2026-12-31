// expect: exit 1
// [dcl.align]/1, [class.pre]/2 (S77; before, not in the reference yet): an alignment-specifier in a class-head appertains to the
// class, whose alignment it raises and its size with it ([dcl.align]/4; Itanium C++ ABI 2.4)
struct alignas(8) S { int v = 1; };
static_assert(alignof(S) == 8 && sizeof(S) == 8);
int main() { S s; return s.v; }
