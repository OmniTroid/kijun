// expect: ill-formed
// [dcl.mptr]/4: no pointer to a member of reference type
struct S { int& r; }; int main() { int S::* p = &S::r; return 0; }
