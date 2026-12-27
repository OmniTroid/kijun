// expect: ill-formed
// [stmt.return]/6: a returned reference bound to a temporary expression through a static_cast to a reference to a
// derived class (before S44 a stop)
struct B { int b; };
struct D : B { int d; };
const D& f() { return static_cast<const D&>(static_cast<const B&>(D{{1}, 2})); }
int main() { return 0; }
