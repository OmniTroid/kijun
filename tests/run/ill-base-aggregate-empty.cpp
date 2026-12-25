// expect: ill-formed
// [dcl.init.aggr]/15: an empty base class has no elements, so the first clause appertains to it
struct E {}; struct D : E { int x; }; int main() { D d = {1}; return d.x; }
