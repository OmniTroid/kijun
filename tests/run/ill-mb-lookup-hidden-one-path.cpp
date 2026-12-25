// expect: ill-formed
// [class.member.lookup]/9 (the non-virtual part of its example): B::y hides the y of B's W, but not
// that of C's W, so `y` in D is ambiguous
struct W { int g(); int y; };
struct B : W { int g(); int y; };
struct C : W { };
struct D : B, C { void glorp(); };
void D::glorp() { y++; }
int main() { D d; d.glorp(); return 0; }
