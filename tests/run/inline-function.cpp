// expect: exit 12
// [dcl.inline]/2, /4: inline functions: defined inline, declared inline then defined, called before the
// definition (/4, note), redeclared without inline after the first inline declaration, and in a namespace
inline int f() { return 3; }
inline int g();
int h() { return g(); }
inline int g() { return 4; }
inline int k();
int k() { return 2; }
namespace N { inline int m() { return 1; } }
namespace M { int n(); }
inline int M::n() { return 2; }
int main() { return f() + h() + k() + N::m() + M::n(); }
