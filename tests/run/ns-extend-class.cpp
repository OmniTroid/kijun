// expect: exit 7
// [namespace.def.general]/2: a second namespace-definition of N extends it; [basic.scope.namespace]/1:
// its scope includes the namespace-body of every definition, so a class declared in one part is
// defined in another ([basic.link]/8: the same target scope)
namespace N { struct C; int use(C* p); }
namespace N { struct C { int v = 7; }; }
namespace N { int use(C* p) { return p->v; } }
int main() { N::C c; return N::use(&c); }
