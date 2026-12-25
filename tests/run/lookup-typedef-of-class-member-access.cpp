// expect: exit 7
// [dcl.typedef]/2, [class.qual]/1: a typedef-name for a class names its members in a qualified name
struct A { typedef int T; static const int k = 6; };
typedef A AA;
using AB = A;
int main() { AA::T t = AA::k; AB::T u = 1; return t + u; }
