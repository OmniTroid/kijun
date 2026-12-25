// expect: ill-formed
// [class.protected]/1: a member of a protected base accessed through an object of the class derived from it
struct B { int m = 1; }; struct D : protected B { }; struct E : D { int f(D& d) { return d.m; } }; int main() { E e; D d; return e.f(d); }
