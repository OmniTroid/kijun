// expect: exit 4
// [basic.link]/3, /4: static variables and functions in an unnamed namespace
namespace { static int v = 1; static int f() { return 3; } }
int main() { return v + f(); }
