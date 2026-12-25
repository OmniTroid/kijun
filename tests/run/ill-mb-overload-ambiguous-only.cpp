// expect: ill-formed
// [over.best.ics.general]/7: the derived-to-base conversion to an ambiguous base is formed, the
// only candidate is selected, and its argument's conversion is ill-formed ([dcl.init.ref]/5)
struct A { }; struct B : A { }; struct C : A { }; struct D : B, C { };
int k(const A&) { return 1; }
int k(long) { return 2; }
int main() { D d; return k(d); }
