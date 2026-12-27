// expect: exit 2
// [class.temporary]/6, /11: references with static storage duration extend the temporaries of a static_cast, a
// C-style cast and a comma's right operand; they are destroyed after main returns, in the reverse order of their
// construction, the left operand's temporary at the end of its full-expression
extern "C" int putchar(int);
struct S { int v; ~S() { putchar(48 + v); } };
const S& r1 = static_cast<const S&>(S{1});
const int& r2 = (const int&)2;
const int& r3 = (S{3}, S{4}.v);
int main() { putchar('|'); return r2 + r1.v - 1; }
