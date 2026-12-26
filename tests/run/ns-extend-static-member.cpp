// expect: exit 34
// [namespace.def.general]/2, [class.static.data]/3: a static data member declared in a class of N
// is defined in a later part of N, and another outside N by a qualified declarator-id
// ([dcl.meaning.general]/3)
namespace N { struct C { static int s; static int t; }; }
namespace N { int C::s = 30; }
int N::C::t = 4;
int main() { return N::C::s + N::C::t; }
