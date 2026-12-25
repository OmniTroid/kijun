// expect: ill-formed
// [dcl.meaning.general]/3: the definition does not match the declaration (const)
struct S { int f(); }; int S::f() const { return 0; } int main() { return 0; }
