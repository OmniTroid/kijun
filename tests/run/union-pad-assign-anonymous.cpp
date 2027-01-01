// expect: exit 8
// [class.union.general]/5, [class.union.anon]/1 (S87): an anonymous union member's active member changed by `s.e = E()`: `e`'s byte
// is `s.i`'s byte 0, 1. Before S87 a stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
struct S { union { E e; int i; }; int k; };
int main() { S s; s.i = 1; s.e = E(); return rd(&s) + 7; }
