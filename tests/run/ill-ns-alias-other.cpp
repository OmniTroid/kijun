// expect: ill-formed
// [basic.scope.scope]/6: an alias redeclared for another namespace: the declarations of B denote two
// entities
namespace A { }
namespace C { }
namespace B = A;
namespace B = C;
int main() { return 0; }
