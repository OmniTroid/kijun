// expect: ill-formed
// [class.access.base]/1: a public member of a private base class is private in the derived class
struct B { int m = 1; }; class D : B { }; int main() { D d; return d.m; }
