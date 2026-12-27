// expect: exit 1
// [dcl.inline]/2, [dcl.stc]/4: inline beside static at namespace scope (not in the reference before S40)
static inline int f() { return 1; }
int main() { return f(); }
