// expect: exit 0
// [class.copy.ctor]/8 and its note (S91): no move constructor is implicitly declared for a class with a user-declared
// destructor, copy constructor or copy assignment operator, so the copy constructor copies an xvalue
extern "C" int putchar(int);
struct M { int v = 2; M() {} M(const M& o) : v(o.v) { putchar(67); } M(M&& o) : v(o.v) { putchar(77); } };
struct S { M m; ~S() {} };
struct T { M m; T() {} T(const T& o) : m(o.m) {} };
struct U { M m; U& operator=(const U&) = default; };
int main() { S a; S b = static_cast<S&&>(a); putchar(10); T c; T d = static_cast<T&&>(c); putchar(10); U e; U f = static_cast<U&&>(e); putchar(10); return 0; }
