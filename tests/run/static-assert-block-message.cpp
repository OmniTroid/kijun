// expect: exit 0
// [dcl.pre]/1, /13, [stmt.dcl]/1: a static_assert-declaration in a block, with a static_assert-message
int main() { static_assert(1 + 1 == 2, "ok"); return 0; }
