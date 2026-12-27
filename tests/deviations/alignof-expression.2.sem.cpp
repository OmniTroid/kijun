// expect: ill-formed
// [expr.alignof]/1, [dcl.name]/1: `int(a)` is no nofun-type-id (a name in it), and alignof has no expression form
int main() { int a = 1; return alignof(int(a)) == alignof(int) ? 0 : 1; }
