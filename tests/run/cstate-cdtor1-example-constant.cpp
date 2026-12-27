// expect: exit 3
// [class.cdtor]/1, its first example without `extern`: `pa = &bobj`, `p1 = &bobj.a` and `p2 = &bobj.y.i` are constant
// expressions ([expr.const.core]/9 treats bobj as within its lifetime throughout the evaluation), so the variables
// are constant-initialized ([basic.start.static]/2) and nothing refers to bobj before its constructor begins; the
// example's comments ("undefined behavior") describe dynamic initialization (MODEL.md 14 [I], candidate Core issue).
// Clang and GCC initialize them statically. x, dynamically initialized before bobj, reads them.
struct X { int i; };
struct Y : X { Y(); };                  // non-trivial
Y::Y() {}
struct A { int a; };
struct B : public A { int j; Y y; };    // non-trivial
int f();
int x = f();
B bobj;
A* pa = &bobj;
int* p1 = &bobj.a;
int* p2 = &bobj.y.i;
int f() { return pa != nullptr && p1 != nullptr && p2 != nullptr; }
int main() { return x + (pa == &bobj ? 2 : 0); }
