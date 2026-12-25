// expect: ill-formed
// [over.match.best.general]/3: `int A::*` to `int B::*` and to `int C::*` for classes B and C neither
// derived from the other are indistinguishable conversions of one rank ([over.ics.rank]/4.5 does not
// apply), so the call is ambiguous
struct A { int a; };
struct B : A { };
struct C : A { };
int f(int B::*) { return 1; }
int f(int C::*) { return 2; }
int main() { return f(&A::a); }
