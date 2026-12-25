// expect: ill-formed
// [class.access.general]/1: a private member named to form a pointer to member
class C { int a; }; int main() { int C::* p = &C::a; return 0; }
