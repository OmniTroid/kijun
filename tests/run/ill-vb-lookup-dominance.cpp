// expect: ill-formed
// [class.member.lookup]/9 (its example): y++ is ambiguous: B::y and C's W::y
struct V { int f() { return 1; } int x; };
struct W { int g() { return 2; } int y; };
struct B : virtual V, W { int f() { return 3; } int x; int g() { return 4; } int y; };
struct C : virtual V, W { };
struct D : B, C { int glorp() { y++; return 0; } };
int main() { D d; return d.glorp(); }
