// expect: ill-formed
// [dcl.stc]/6, [dcl.link]/8 (its example): static after a declaration with C language linkage
extern "C" int f();
static int f() { return 1; }
int main() { return f(); }
