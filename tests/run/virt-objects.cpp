// expect: exit 234
// [expr.call]/2: virtual calls for a member, a copy of an object containing one ([class.copy.ctor]/15),
// an array element, a temporary ([class.temporary]/2) and a function's result object, each initialized
// by a constructor that records its dynamic type ([class.cdtor]/4)
struct P { virtual int f() { return 1; } };
struct Q : P { int f() override { return 2; } int y = 7; };
struct O { Q p; int x = 3; };
Q make() { return Q(); }
const P cp;
int main() { O a; O b = a; Q arr[3]; P* pa = &arr[1]; Q qq; qq = make(); return b.p.f() * 1 + pa->f() * 10 + Q().f() * 100 % 256 + make().f() + 0 + b.x + qq.y; }
