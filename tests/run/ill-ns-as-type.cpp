// expect: ill-formed
// [dcl.type.simple]: a namespace-name is not a type-name
namespace N { int x = 1; }
int main() { N n; return 0; }
