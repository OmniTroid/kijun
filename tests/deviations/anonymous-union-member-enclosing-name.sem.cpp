// expect: exit 3
// [class.union.anon]/1, [basic.scope.scope]/4: the names of the members of a static anonymous union of a
// named namespace are bound in that namespace scope, so they do not conflict with a global variable of
// their name, which N::a does not find
int a = 1;
namespace N { static union { int a; }; }
int main() { N::a = 2; return ::a + N::a; }
