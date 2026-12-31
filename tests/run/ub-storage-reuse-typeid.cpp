// expect: undefined
// [basic.life]/2, /8 (S74; a bug since S69: typeid read the record of the dynamic type of an object a reuse had ended, exit 1): a float
// in the storage of p.x ends p, a polymorphic class without base classes; typeid(*pp) is a glvalue referring to p used as the operand
// of typeid
#include <new>
#include <typeinfo>
struct P { virtual ~P() {} int x = 0; };
int main() { P p; P* pp = &p; new (&p.x) float(1.5f); bool r = typeid(*pp) == typeid(P); new (&p) P; return r; }
