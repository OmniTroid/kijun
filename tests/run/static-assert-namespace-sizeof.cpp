// expect: exit 0
// [dcl.pre]/1, /13: a static_assert-declaration at namespace scope
static_assert(sizeof(int) == 4);
int main() { return 0; }
