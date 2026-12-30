// expect: ill-formed
// [basic.stc.dynamic.general]/1, [namespace.qual]/1 (S67): an allocation function is declared in the global scope only, so the
// qualified lookup of operator new in a named namespace finds nothing ([basic.lookup.general]/1)
namespace N {}
int main() { void* p = N::operator new(4); return p ? 0 : 1; }
