// expect: exit 4
// [basic.lookup.udir]/1: the lookup of a using-directive's namespace-name considers only namespace names,
// so the member type N of the enclosing class does not hide the namespace N
namespace N { int v = 4; }
struct S { struct N { }; int f() { using namespace N; return v; } };
int main() { S s; return s.f(); }
