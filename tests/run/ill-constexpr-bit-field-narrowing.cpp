// expect: ill-formed
// [dcl.init.list]/7.4: a constant source whose value after integral promotions does not fit is narrowing: the value
// 300 of a bit-field `int i : 20` into `signed char`
struct S { unsigned b : 3; int i : 20; };
constexpr S s{5, 300};
signed char d{s.i};
int main() { return d; }
