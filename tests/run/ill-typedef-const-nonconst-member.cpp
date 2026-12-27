// expect: ill-formed
// [over.match.funcs.general]/5: a non-const member function is not called on an object of a type alias of
// `const S`
struct S { int a; int f() { return a; } };
typedef const S CS;
CS s{1};
int main() { return s.f(); }
