// expect: undefined
// [basic.life]/2, /7 (S74; a bug since S69: the cast read the record of the dynamic type of an object a reuse had ended, exit 1): a float
// in the storage of p.x ends p; dynamic_cast<void*>(pp) uses the pointer as the operand of a dynamic_cast
#include <new>
struct P { virtual ~P() {} int x = 0; };
int main() { P p; P* pp = &p; new (&p.x) float(1.5f); void* q = dynamic_cast<void*>(pp); new (&p) P; return q != nullptr; }
