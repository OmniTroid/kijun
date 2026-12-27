// expect: exit 8
// [dcl.spec.general]/1, [dcl.stc]/4: static after other decl-specifiers of a block variable
int f() { int static a = 0; const static int b = 1; unsigned static c = 0; c += 2; return a + b + (int)c; }
int main() { f(); return f() + 3; }
