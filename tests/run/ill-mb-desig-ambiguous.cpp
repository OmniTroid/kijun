// expect: ill-formed
// [dcl.init.list]/3.1, example: the lookup set for x in D is ambiguous ([dcl.init.aggr]/4)
struct A { int x; int y; int z; };
struct C { int p; int x; };
struct D : A, C { };
int main() { D h{.x = 2}; return 0; }
