// expect: ill-formed
// [class.mem.general]/8, [basic.scope.scope]/4: the same `&`-qualified operator declared twice in the member-specification (S89)
struct S { int v; S& operator=(const S&) & = default; S& operator=(const S&) & = default; };
int main() { return 0; }
