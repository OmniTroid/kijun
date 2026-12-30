// expect: not in the reference yet
// a const-qualified allocated type in the storage of a subobject: whether the new subobject is a const object
// ([basic.type.qualifier]/1) is not modelled
#include <new>
struct P { int a; int b; };
int main() { P p{1, 2}; const int* q = new (&p.b) const int(3); return *q; }
