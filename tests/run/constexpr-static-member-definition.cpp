// expect: exit 5
// [dcl.constexpr]/1, /6: constexpr on the definition outside the class of a const static data member declared
// in it without an initializer, usable in constant expressions after it; and constexpr on the definition of one
// initialized in its class ([class.static.data]/4)
struct S { static const int n; static const int k = 2; };
constexpr int S::n = 3;
constexpr int S::k;
enum E { e = S::n + S::k };
int main() { return e; }
