// expect: exit 0
// prints 1XYay1x0
// [stmt.dcl]/3, [basic.start.term]/4: during a's destruction x and then y are first initialized (y's constructor passes x's
// declaration a second time, which does nothing), and a's destructor passes x's again; y, constructed last, is destroyed
// first, and its destructor passes x's declaration once more before x is destroyed: no initialization again
extern "C" int putchar(int);
struct X { int v; X() : v(1) { putchar('X'); } ~X() { putchar('x'); } };
int f() { static X x; return x.v; }
struct Y { Y() { putchar('Y'); f(); } ~Y() { putchar('y'); putchar('0' + f()); } };
void g() { static Y y; }
struct A { ~A() { f(); g(); f(); putchar('a'); } };
struct C { char k; ~C() { putchar(k); } };
C c0{'0'}; A a; C c1{'1'};
int main() {}
