// expect: not in the reference yet
// [dcl.pre]/10: a static_assert-declaration at namespace scope
static_assert(sizeof(int) == 4);
int main() { return 0; }
