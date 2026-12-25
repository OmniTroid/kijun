// expect: exit 9
// [basic.types.general]/5, [class.mem.general]/8: a class declared in a block is incomplete until
// the closing brace of its definition and complete after it.
int main() { struct L; L* p = 0; struct L { int x; int y; }; return sizeof(L) + (p == 0); }
