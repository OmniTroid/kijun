// expect: exit 0
// [class.copy.ctor]/10, /12, /16 (S91): a union whose variant member's defaulted move and copy constructors are trivial has
// trivial copy and move constructors, which copy the object representation
struct M { int v; M() = default; M(const M&) = default; M(M&&) = default; };
union U { M m; int i; };
int main() { U a; a.i = 3; U b = a; U c = static_cast<U&&>(a); return b.i + c.i - 6; }
