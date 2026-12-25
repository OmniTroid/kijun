// expect: exit 4
// [basic.scope.hiding]/1: a parameter of a member function hides a member type of its class
struct C { typedef int T; int f(int T) { return T + 1; } };
int main() { C c; return c.f(3); }
