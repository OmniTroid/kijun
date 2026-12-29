// expect: exit 0
// prints c3s3a7s7c0
// [stmt.dcl]/3, /4, [class.temporary]/6, /11, [basic.start.term]/4, [dcl.init.general]/21: r's temporary, extended to
// static storage duration, is created when f first runs, in c1's initialization, so r and it are deemed constructed
// before c1 and destroyed after it, the temporary just after r; q is first initialized during the destruction of a
// (MODEL.md 14's S59 [I]): its temporary is destroyed when a's destruction completes, before c0's
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) {} ~S() { putchar('s'); putchar('0' + v); } };
struct C { int k; ~C() { putchar('c'); putchar('0' + k); } };
int f() { static const S& r = S(3); return r.v; }
C c0{0};
struct A { ~A() { static const S& q = S(7); putchar('a'); putchar('0' + q.v); } };
A a;
C c1{f()};
int main() { return f() - 3; }
