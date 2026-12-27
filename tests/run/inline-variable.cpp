// expect: exit 9
// [dcl.inline]/2: inline variables at namespace scope (in a named and an unnamed namespace), one entity in the
// translation unit; constant-initialized
inline int v = 3;
inline const int w = 4;
namespace N { inline int x = 1; }
namespace { inline int y = 1; }
int main() { return v + w + N::x + y; }
