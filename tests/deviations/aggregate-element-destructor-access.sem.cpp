// expect: ill-formed
// [dcl.init.aggr]/10: aggregate initialization of D potentially invokes the destructor of its base
// class element from main, where B's protected destructor is not accessible ([class.protected]/1);
// `D d;` would be well-formed, D's own destructor destroying the base class subobject.
struct B { int v = 1; protected: ~B() = default; };
struct D : B {};
int main() { D d{}; return d.v; }
