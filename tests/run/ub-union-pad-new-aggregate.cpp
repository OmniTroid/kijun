// expect: undefined: read of an indeterminate value of unsigned char type where it is none of the uses that may produce one (the initialization of or assignment to an object of that type, an operand of a conditional, comma or cast to that type the use carries, a discarded-value expression): an integral promotion, another conversion, an operand of a built-in operator or a condition [basic.indet]/2
// [dcl.init.aggr]/6, [basic.indet]/1, /2 (S87): `new A{}` copy-initializes the union member from {} with no zero-initialization, so
// its byte keeps the indeterminate value of the storage obtained; `rd` returns it as an int, none of [basic.indet]/2's uses
struct E { };
static int rd(const void* v) { return *static_cast<const unsigned char*>(v); }
union U { E e; int i; };
struct A { U u; int k; };
int main() { A* p = new A{}; int r = rd(p) + 7; delete p; return r; }
