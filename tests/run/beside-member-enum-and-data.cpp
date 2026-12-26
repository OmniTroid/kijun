// expect: exit 8
// [basic.scope.scope]/4: a data member after a member enumeration of its name, unscoped and scoped
// (before S31: not in the reference yet)
struct S { enum E { a, b }; int E; enum class F { c, d }; int F; };
int main() { S s{3, 3}; enum S::E e = S::b; enum S::F f = S::F::d; return s.E + s.F + e + (int)f; }
