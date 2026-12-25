// expect: ill-formed
// [basic.lookup.general]/2: a namespace-scope name declared after the class is not found from an in-class body
struct S { int g() { return h(); } }; int h() { return 1; } int main() { return S{}.g(); }
