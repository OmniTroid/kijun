// expect: ill-formed
// [dcl.meaning.general]/3: an out-of-class definition must match a member
struct S { int f(); }; int S::g() { return 0; } int main() { return 0; }
