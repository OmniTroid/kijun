// expect: exit 3
// [dcl.stc]/4: static on a block variable of a class type defined in the declaration
int f() { static struct { int x; } s; return ++s.x; }
int main() { f(); f(); return f(); }
