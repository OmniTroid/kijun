// expect: exit 0
// [dcl.constexpr]/1: a constexpr function of a namespace defined by a qualified name ([dcl.meaning.general]/3), and one
// with C language linkage ([dcl.link])
namespace N { constexpr int f(); }
constexpr int N::f() { return 2; }
extern "C" constexpr int g() { return 1; }
int main() { return N::f() + g() - 3; }
