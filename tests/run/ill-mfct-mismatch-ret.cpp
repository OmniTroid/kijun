// expect: ill-formed
// [dcl.meaning.general]/3: the definition does not match the declaration (return type)
struct S { int f(); }; long S::f() { return 0; } int main() { return 0; }
