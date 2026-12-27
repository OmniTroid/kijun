// expect: exit 5
// [dcl.stc]/1, /4: static on the init-declarators of a declaration that defines a class and an enumeration
static struct { int x; } s = {5};
static enum { r, g, b } c = b;
int main() { return s.x + (int)c - 2; }
