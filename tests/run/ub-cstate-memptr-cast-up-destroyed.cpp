// expect: undefined: a non-static member of an object referred to after its destructor finished [class.cdtor]/1
// [expr.static.cast]/11, [expr.mptr.oper]/4: pm, cast from `int D::*` to `int B::*`, applies to a B that
// is the base class subobject of a D and selects D's member y. g, defined before d, is destroyed after
// it ([basic.start.term]/4); its destructor applies pm through a pointer to d's B kept from before,
// referring to a non-static member of d after D's destructor finished ([class.cdtor]/1; MODEL.md 14 [I]:
// the steps from d, the object the value applies to, are checked). Clang and GCC do not diagnose it at
// run time.
struct B { int x = 1; };
struct D : B { int y; D(int v) : y(v) {} ~D() {} };
int B::* pm = static_cast<int B::*>(&D::y);
B* pb = nullptr;
struct G { int r = 0; ~G() { if (pb) r = (*pb).*pm; } };
G g;
D d(7);
B* keep = (pb = &d);
int main() { return d.*static_cast<int D::*>(pm) - 7; }
