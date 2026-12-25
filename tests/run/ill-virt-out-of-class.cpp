// expect: ill-formed
// [dcl.fct.spec]/2: `virtual` only in the initial declaration of a non-static member function, not in
// its definition outside the class
struct A { virtual int f(); };
virtual int A::f() { return 1; }
int main() { A a; return a.f(); }
