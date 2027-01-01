// expect: ill-formed: line 6: the selected constructor is deleted
// [class.copy.ctor]/12, /10: a copy constructor explicitly defaulted after its first declaration is user-provided, so not trivial; a union with a variant member of the class has a deleted defaulted copy constructor (S86)
struct S { int x; S(const S&); S() {} };
S::S(const S&) = default;
union U { S s; int i; };
int main() { U u{.i = 1}; U v(u); return 0; }
