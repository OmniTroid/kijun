// expect: ill-formed
// [dcl.type.cv]/1: a type alias of a const-qualified type named by a qualified name (`N::CI`, `S::CI`)
namespace N { typedef const int CI; }
struct S { using CI = const int; };
N::CI x = 3;
S::CI y = 4;
int main() { x = 4; y = 5; return 0; }
