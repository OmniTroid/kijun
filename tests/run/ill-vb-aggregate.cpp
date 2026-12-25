// expect: ill-formed
// [dcl.init.aggr]/1: a class with a virtual base class is not an aggregate
struct V { int v; };
struct D : virtual V { int d; };
int main() { D d = { 1 }; return d.d; }
