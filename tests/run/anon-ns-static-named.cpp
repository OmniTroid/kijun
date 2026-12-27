// expect: exit 9
// [class.union.anon]/2: static, in a named namespace
namespace N { static union { int a; long b = 4; }; }
int main() { int r = (int)N::b; N::a = 5; return r + N::a; }
