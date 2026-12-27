// expect: exit 7
// [basic.link]/3, [dcl.stc]/6: static functions; a redeclaration without static keeps internal linkage
static int f();
int f() { return 3; }
static int g() { return 4; }
namespace N { static int h() { return 0; } }
int main() { return f() + g() + N::h(); }
