// expect: ill-formed
// [expr.prim.id.qual]/3: a declaration with a declarative nested-name-specifier inhabits a scope that
// contains the entity it redeclares; R does not enclose Q ([dcl.meaning.general]/3's example)
namespace Q { namespace V { void g(); } }
namespace R { void Q::V::g() { } }
int main() { return 0; }
