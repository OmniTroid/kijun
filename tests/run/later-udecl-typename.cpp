// expect: not in the reference yet
// [namespace.udecl]/1, [temp.res.general]: a using-declarator with typename
namespace N { typedef int T; }
using typename N::T;
int main() { T t = 0; return t; }
