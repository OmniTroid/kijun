// expect: exit 0
// [class.copy.ctor]/8 (S91): a union with a user-declared copy constructor has no implicit move constructor, so the implicit
// move constructor of a class with it as a member selects the union's copy constructor
extern "C" int putchar(int);
struct M { int v = 2; M() {} M(const M& o) : v(o.v) { putchar(67); } M(M&& o) : v(o.v) { putchar(77); } ~M() {} };
union U { M m; int i; U() : i(1) {} U(const U& o) : i(o.i) { putchar(99); } ~U() {} };
struct S { U u; };
int main() { S a; S b = static_cast<S&&>(a); putchar(10); return b.u.i - 1; }
