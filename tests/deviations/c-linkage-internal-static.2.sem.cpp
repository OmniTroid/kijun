// expect: exit 1
// [dcl.link]/5: the name declared static earlier has internal linkage, so the linkage-specification
// gives the later declaration no C language linkage
static int f();
extern "C" int f() { return 1; }
int main() { return f(); }
