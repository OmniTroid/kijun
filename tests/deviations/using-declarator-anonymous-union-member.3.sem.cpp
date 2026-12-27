// expect: ill-formed
// [enum.udecl]/2, [namespace.udecl]/10: the enumerator a using-enum-declaration names and a member of
// a static anonymous union of its name
enum E { a };
using enum E;
namespace N { using enum ::E; static union { int a; }; }
int main() { return 0; }
