// expect: exit 4
// [dcl.fct]/11's example, [dcl.fct]/12's example (S93): member functions declared through a typedef-name of function
// type, a static one and a `const F` one (the const ignored), defined outside the class, and a data member of pointer
// type
struct S {
  typedef int F(int);
  F* p;
  static F m;
  F n;
  const F c;
};
int S::m(int x) { return x + 1; }
int S::n(int x) { return x + p(x); }
int S::c(int x) { return -x; }
int main() { S s; s.p = S::m; return s.n(2) + s.c(1); }
