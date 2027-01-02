// expect: ill-formed: line 4: a pointer to function is no pointer to a completely-defined object type, the operand of additive arithmetic ([expr.add]/1, /2)
// [expr.post.incr]/1, [expr.add]/1 (S92): no increment of a pointer to function. GCC 16 accepts it, Clang 21 rejects it.
int g(int x) { return x; }
int main() { int (*p)(int) = g; p++; return 0; }
