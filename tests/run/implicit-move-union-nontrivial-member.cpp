// expect: exit 0
// [class.copy.ctor]/10 and its note (S91): a variant member whose selected move constructor is not trivial deletes the
// union's implicit move constructor, which is then no candidate ([over.match.funcs.general]/9): its trivial copy constructor
// copies the xvalue, also through a class with the union as a member
struct M { int v; M() = default; M(const M&) = default; M(M&&) {} };
union U { M m; int i; };
struct W { U u; };
int main() { U a; a.i = 3; U c = static_cast<U&&>(a); W w; w.u.i = 4; W x = static_cast<W&&>(w); return c.i + x.u.i - 7; }
