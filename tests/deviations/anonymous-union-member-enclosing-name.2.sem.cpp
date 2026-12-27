// expect: exit 3
// [basic.scope.scope]/4: the member of an anonymous union of an unnamed namespace and a global
// variable of its name inhabit different scopes; ::a is the global one
int a = 1;
namespace { static union { int b; }; }
namespace N { namespace { static union { int a; }; } }
int main() { N::a = 2; return ::a + N::a; }
