// expect: exit 5
// [dcl.type.elab]/2, [class.mem.general]/8: `struct x;` after a data member of its name declares a member
// class, which a later member-declaration defines
struct S { int x; struct x; struct x* p; struct x { int v; }; };
int main() { struct S::x t{3}; S s{2, &t}; return s.x + s.p->v; }
