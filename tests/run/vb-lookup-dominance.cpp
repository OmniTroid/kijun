// expect: exit 9
// [class.member.lookup]/9 (its example): B::x and B::f hide V::x and V::f, reached also through C,
// along a path that does not pass through B
struct V { int f() { return 1; } int x; };
struct W { int g() { return 2; } int y; };
struct B : virtual V, W { int f() { return 3; } int x; int g() { return 4; } int y; };
struct C : virtual V, W { };
struct D : B, C { int glorp() { x = 5; x++; return f() + x; } };
int main() { D d; return d.glorp(); }
