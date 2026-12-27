// expect: exit 3
// [dcl.inline], [dcl.stc]/4: inline beside static at namespace scope, in either order
static inline int f() { return 1; }
inline static int v = 2;
int main() { return f() + v; }
