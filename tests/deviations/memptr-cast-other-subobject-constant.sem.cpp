// expect: ill-formed
// [expr.const.core]/2, [expr.static.cast]/11 per subobject (MODEL.md 14 [I]): the cast of A::a as a member
// of D's B side to `int C::*` is undefined, so not a core constant expression (Clang agrees)
struct A { int a; };
struct B : A { int b; };
struct C : A { int c; };
struct D : B, C { int d; };
enum { E = static_cast<int C::*>(static_cast<int D::*>(static_cast<int B::*>(&A::a))) != 0 };
int main() { return E; }
