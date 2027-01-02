// expect: exit 9
// [dcl.typedef]/1, /2 (S93; before, a stop): `typedef int F(int);` and `using G = int(int);` denote a function type,
// over which `*` and `&` form a pointer and a reference to function
typedef int F(int);
using G = int(int);
int g(int x) { return x + 1; }
F* p = g;
F& r = g;
G* q = &g;
int main() { return p(1) + r(2) + q(3); }
