// expect: ill-formed
// [class.static.data]/4, [basic.def.odr]/2: a constexpr static data member, defined in its class, is redeclared outside it only with no initializer
struct S { static constexpr int n = 5; };
constexpr int S::n = 5;
int main() { return S::n; }
