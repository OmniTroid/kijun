// expect: exit 5
// [dcl.fct.def.delete]/1: deleted functions declared static, with C language linkage and in a linkage-specification (S86)
static void f(int) = delete;
static int f(long) { return 5; }
extern "C" void g(int) = delete;
extern "C" { void h(int) = delete; }
int main() { return f(1L); }
