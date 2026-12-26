// expect: ill-formed
// [basic.scope.scope]/6: a namespace alias named like a variable of the same scope is another entity
namespace A { }
int B = 1;
namespace B = A;
int main() { return 0; }
