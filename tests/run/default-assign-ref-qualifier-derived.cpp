// expect: exit 0
// [class.copy.assign]/12: D's implicit copy assignment operator assigns its base class subobject, an lvalue, by S's
// `&`-qualified defaulted operator (S89)
struct S { int v; S& operator=(const S&) & = default; };
struct D : S { int w; };
int main() { D a, b; a.v = 1; b.v = 5; b.w = 2; a = b; return a.v + a.w == 7 ? 0 : 1; }
