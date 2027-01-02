// expect: ill-formed: line 4: a pointer to function is no pointer to a completely-defined object type, the operand of additive arithmetic ([expr.add]/1, /2)
// [expr.add]/1 (S92): no addition of a pointer to function and an integer. GCC 16 accepts it (-Wpointer-arith), Clang 21 rejects it.
int g(int x) { return x; }
int main() { int (*p)(int) = g; p + 1; return 0; }
