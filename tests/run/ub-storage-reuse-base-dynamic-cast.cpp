// expect: undefined
// [basic.life]/2, /7 (S74): after a reuse of a polymorphic base class subobject's storage, the old pointer is used as the operand of a
// dynamic_cast (its fourth bullet); the run-time check reads no record of a dynamic type
#include <new>
struct B { virtual ~B() {} int v = 0; };
struct D : B { int w = 0; };
int main() { D d; B* pb = &d; new (pb) float(1.5f); D* q = dynamic_cast<D*>(pb); new (&d) D; return q != nullptr; }
