// expect: ill-formed
// [dcl.init.aggr]/1: nor one with an indirect virtual base class
struct V { int v; };
struct B : virtual V { };
struct D : B { int d; };
int main() { D d = { {}, 1 }; return d.d; }
