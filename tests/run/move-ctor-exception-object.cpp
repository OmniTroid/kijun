// expect: exit 0
// [except.throw]/3 (S91): the exception object is copy-initialized from the xvalue operand by the move constructor
extern "C" int putchar(int);
struct S { int v = 1; S() {} S(const S& o) : v(o.v) { putchar(67); } S(S&& o) : v(o.v) { putchar(77); } };
int main() { S s; try { throw static_cast<S&&>(s); } catch (S& e) { putchar(10); return e.v - 1; } return 9; }
