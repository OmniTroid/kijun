// expect: ill-formed
// [class.access.general]/1: a private member named outside the class
class C { int x; }; int main() { C c{}; return c.x; }
