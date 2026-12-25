// expect: ill-formed
// [expr.const.core]/2: a conversion with undefined behavior ([conv.mem]/2: M neither contains D0::m nor
// is a base class of D0) is not a core constant expression, so the enumerator's value is not an
// integral constant expression ([dcl.enum]/2)
struct X { };
struct L : X { };
struct D0 : L { int m; };
struct M : X { int q; };
enum { E = static_cast<int M::*>(static_cast<int X::*>(static_cast<int L::*>(&D0::m))) != 0 };
int main() { return E; }
