// expect: ill-formed
// [basic.lookup.elab]/2: the type-only lookup of `x` in S finds no type-name, only a data member
struct S { int x; };
struct S::x* p = nullptr;
int main() { return 0; }
