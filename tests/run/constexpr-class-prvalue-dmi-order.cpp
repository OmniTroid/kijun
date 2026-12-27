// expect: exit 12
// [basic.start.static]/2, [class.base.init]/9: a default member initializer that is a class prvalue conditional or
// comma, used by the implicitly defined default constructor, initializes the member itself: constant initialization
// (S49; before, dynamic)
struct S { int v; };
struct T { S s = true ? S{1} : S{2}; S r = (S{3}, S{2}); };
int f();
int y = f();
T t;
int f() { return t.s.v * 10 + t.r.v; }
int main() { return y; }
