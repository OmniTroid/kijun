// expect: undefined
// [basic.life]/2, /7, [conv.ptr]/3 (S74): a float in the storage of d.d ends d; converting the old pointer to d to a pointer to its
// virtual base class is [basic.life]/7's third bullet (a pointer to a transitively virtual base class)
#include <new>
struct V { int v = 0; };
struct D : virtual V { int d = 0; };
int main() { D d; D* pd = &d; new (&d.d) float(1.5f); V* pv = pd; new (&d) D; return pv != nullptr; }
