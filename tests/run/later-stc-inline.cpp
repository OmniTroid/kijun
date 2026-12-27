// expect: not in the reference yet
// [dcl.inline]: inline beside static, outside the subset
static inline int f() { return 1; }
int main() { return f(); }
