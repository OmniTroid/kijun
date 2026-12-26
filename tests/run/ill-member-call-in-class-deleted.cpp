// expect: ill-formed
// [dcl.fct.def.delete]/2: a call in the definition of S of its deleted static member function
struct S { static int f() = delete; static inline int x = S::f(); };
int main() { return 0; }
