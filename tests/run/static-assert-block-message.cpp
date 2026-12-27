// expect: not in the reference yet
// [dcl.pre]/10: a static_assert-declaration in a block
int main() { static_assert(1 + 1 == 2, "ok"); return 0; }
