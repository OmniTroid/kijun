// expect: ill-formed
// [class.access.base]/1: a public member of a protected base is protected in the derived class
struct B { int m = 1; }; struct D : protected B { }; int main() { D d; return d.m; }
