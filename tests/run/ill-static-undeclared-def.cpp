// expect: ill-formed
// [dcl.meaning.general]/3: the definition of a static data member the class does not declare
struct S { int x; }; int S::y = 2; int main() { return 0; }
