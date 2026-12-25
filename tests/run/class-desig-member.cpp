// expect: exit 5
// [dcl.init.aggr]/5: a designated member of class type from a braced list or from an object of its class
struct B { int p, q; }; struct A { B b; int y; };
int main() { A a = {.b = {1}, .y = 2}; B bb{3, 4}; A c = {.b = bb}; return a.b.p + c.b.q; }
