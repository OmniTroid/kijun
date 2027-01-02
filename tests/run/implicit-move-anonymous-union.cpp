// expect: exit 0
// [class.copy.ctor]/10, [class.mem.general]/4 (S91): the members of an anonymous union member are variant members of the
// class; one whose move constructor is not trivial deletes the class's implicit move constructor, and its trivial copy
// constructor copies the xvalue
extern "C" int putchar(int);
struct M { int v; M() = default; M(const M&) = default; M(M&& o) : v(o.v) { putchar(77); } };
struct S { union { M m; int i; }; S() : i(3) {} };
int main() { S a; S b = static_cast<S&&>(a); return b.i - 3; }
