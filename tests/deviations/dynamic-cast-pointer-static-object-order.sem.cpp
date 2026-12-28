// expect: exit 0
// [I] MODEL.md 9.2 (S50), [expr.const.core]/2, /9, [basic.start.static]/2: `dynamic_cast<void*>(&d)` for a static object d
// not usable in constant expressions depends on a dynamic type /9 makes constexpr-unknown, so `v` is initialized
// dynamically, after `y = f()` read it (null)
struct B { virtual ~B() {} };
struct D : B { };
int f();
int y = f();
D d;
void* v = dynamic_cast<void*>(&d);
int f() { return v == &d; }
int main() { return y; }
