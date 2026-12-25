// expect: ill-formed
// [dcl.mptr]/4: no pointer to member of type void
struct S { int a; }; void S::* p; int main() { return 0; }
