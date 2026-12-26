// expect: ill-formed
// [basic.scope.scope]/6: a variable named like a namespace alias of the same scope is another entity
namespace A { }
namespace B = A;
int B = 1;
int main() { return 0; }
