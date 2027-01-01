// expect: exit 0
// [class.copy.assign]/9, /7: S's `&`-qualified operator defaulted on its first declaration is not user-provided, so trivial, and
// the union's defaulted copy assignment operator is not deleted ([class.copy.assign]/13; S89)
struct S { int v; S& operator=(const S&) & = default; };
union U { S s; int i; };
int main() { U a{{1}}, b{{4}}; a = b; return a.s.v == 4 ? 0 : 1; }
