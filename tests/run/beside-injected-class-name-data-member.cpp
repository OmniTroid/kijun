// expect: exit 5
// [class.mem.general]/25: a class without a user-declared constructor may have a non-static data member
// named like it; [class.pre]/2, [basic.lookup.general]/4: in its scope `S` finds the data member, the
// injected-class-name discarded, and `struct S` the injected-class-name, a type-only lookup
struct S { int S; int f() { struct S t{2}; return S + t.S; } };
int main() { S s{3}; return s.f(); }
