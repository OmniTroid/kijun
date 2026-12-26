// expect: exit 0
// [basic.scope.scope]/6, example: an alias redeclared for the same namespace, directly and through
// itself, has no effect: the declarations denote one entity (the example's `namespace A = B;` is the
// catalogue's namespace-alias-own-name, which Clang rejects)
namespace A { int a = 1; }
namespace B = A;
namespace B = A;
namespace B = B;
int main() { return B::a == 1 ? 0 : 1; }
