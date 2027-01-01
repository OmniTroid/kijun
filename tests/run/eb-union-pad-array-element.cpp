// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [dcl.init.aggr]/5, /6 (S87): `y[1]`, not explicitly initialized, copy-initialized from {}: its union's byte erroneous. Before S87 a
// stop
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u; int k; };
int main() { A y[2] = {{}}; return rd(&y[1]) + 7; }
