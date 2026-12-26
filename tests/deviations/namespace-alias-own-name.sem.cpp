// expect: exit 0
// [basic.scope.scope]/6, example: `namespace A = B;` where B is an alias of the namespace A declares A
// again for the entity it denotes, so the declarations do not potentially conflict: no effect
namespace A { int a = 1; }
namespace B = A;
namespace A = B;
int main() { return B::a == 1 && A::a == 1 ? 0 : 1; }
