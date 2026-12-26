// expect: exit 0
// [namespace.def.general]/4: an extension of an inline namespace may omit inline, and the namespace
// stays inline
inline namespace N { int a = 1; }
namespace N { int b = 2; }
inline namespace N { int c = 3; }
int main() { return a + b + c == 6 ? 0 : 1; }
