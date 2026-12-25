// expect: ill-formed
// [class.access.general]/1: a member function of another class has no access
class A { int x; }; struct B { int f(A a) { return a.x; } }; int main() { return 0; }
