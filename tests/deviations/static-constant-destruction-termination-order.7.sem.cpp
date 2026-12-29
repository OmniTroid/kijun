// expect: exit 0
// [basic.start.term]/3, /4, [stmt.dcl]/3, [expr.const.defns]/3: d has constant destruction, found at the start of termination
// on its values then (S58's [I]), so it is destroyed after c0; w's destructor, run first, changes d.v, so d's real destruction
// takes a path its hypothetical one did not and first initializes b, which has no constant destruction and is destroyed when
// d's destruction completes (MODEL.md 14's S59 [I]). c0's destructor, run before d's, finds b not yet destroyed (a binary that
// destroys d in /4's order, before c0, destroys b before c0 too, and c0's destructor throws: std::terminate).
bool gone = false;
struct B { ~B() { gone = true; } };
void mk() { static B b; }
struct D { int v; constexpr ~D() { if (v == 7) mk(); v = 0; } };
struct W { D* p; ~W() { p->v = 7; } };
struct C { ~C() { if (gone) throw 0; } };
C c0;
D d{5};
W w{&d};
int main() { return 0; }
