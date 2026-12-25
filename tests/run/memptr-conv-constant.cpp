// expect: exit 75
// [expr.const.core]/2: the conversions of pointers to data members between a base and a derived class
// ([conv.mem]/2, [expr.static.cast]/11) and their comparisons ([expr.eq]/5) are constant expressions, in
// an enumerator's value ([dcl.enum]/2), the initializer of a static const data member
// ([class.static.data]/4) and the constant initializer of a const variable ([expr.const.init])
struct B { int x; int z; };
struct D : B { int y; };
struct S { static const bool b = static_cast<int D::*>(static_cast<int B::*>(&D::y)) == &D::y; };
enum { E = (static_cast<int B::*>(&D::y) != &B::x ? 1 : 0) + (static_cast<int D::*>(&B::x) == &D::x ? 2 : 0) +
           ((int D::*)&B::z != &D::x ? 4 : 0) };
const bool c = (int B::*)&D::y != 0;
int main() { return E * 10 + S::b + c * 4; }
