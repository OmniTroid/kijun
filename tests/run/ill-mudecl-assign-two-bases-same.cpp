// expect: ill-formed
// [namespace.udecl]/10, [over.match.best.general]/3: B1::operator=(int) and B2::operator=(int), named by two
// using-declarators, are both functions and do not conflict; as members of D neither is better, so d = 3 is
// ambiguous
struct B1 { int a = 0; B1& operator=(int) { return *this; } };
struct B2 { int b = 0; B2& operator=(int) { return *this; } };
struct D : B1, B2 { using B1::operator=; using B2::operator=; };
int main() { D d; d = 3; return 0; }
