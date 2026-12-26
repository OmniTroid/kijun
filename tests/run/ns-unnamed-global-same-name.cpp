// expect: exit 0
// [namespace.unnamed]/1, [basic.scope.scope]/6: a global x and an unnamed namespace's x are bound in
// two scopes, so they do not conflict; ::x finds the global one, declared in the global namespace
// itself ([namespace.qual]/1: the nominated namespace is searched only if nothing is found)
int x = 1;
namespace { int x = 2; }
int main() { return ::x == 1 ? 0 : 1; }
