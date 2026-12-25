// expect: ill-formed
// [over.best.ics.general]/7, [over.match.best]/3: `X` and `const X&` are both identity conversions for an lvalue
struct S { int i; S& operator=(S) { return *this; } S& operator=(const S&) { return *this; } }; int main() { S a{1}, b{2}; a = b; return a.i; }
