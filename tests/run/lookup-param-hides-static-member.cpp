// expect: exit 12
// [basic.scope.hiding]/1: the parameter hides the static data member in the body; the qualified
// name finds the member ([class.qual]/1).
struct S { static int c; int f(int c) { return c + S::c; } };
int S::c = 10;
int main() { S s; return s.f(2); }
