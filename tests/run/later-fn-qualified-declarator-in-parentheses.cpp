// expect: not in the reference yet: line 6: a qualified declarator-id in a parenthesized declarator is not in the reference yet
// [dcl.meaning.general]/8 (S93; before, "expected ')'", a false ill-formed report): a member function defined outside
// its class with a parenthesized declarator, `int (*S::h())(int)`
int g(int x) { return x; }
struct S { static int (*h())(int); };
int (*S::h())(int) { return g; }
int main() { return S::h()(0); }
