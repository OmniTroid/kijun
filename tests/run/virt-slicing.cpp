// expect: exit 167
// [dcl.init.general]/16.6.2.1: an object of the base class initialized from one of the derived class is
// a base class object, of dynamic type the base class ([defns.dynamic.type]); [class.copy.assign]/12:
// assignment copies the members and keeps the dynamic types of both objects
struct A { virtual int f() { return 1; } int x = 5; };
struct B : A { int f() override { return 2; } };
int main() { B b; A a = b; A a2(b); A a3; a3 = b; b = B(); A& r = b; return a.f() * 100 + a2.f() * 50 + a3.f() * 10 + r.f() + a.x; }
