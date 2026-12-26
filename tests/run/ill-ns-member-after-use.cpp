// expect: ill-formed
// [basic.lookup.qual.general]/3: a qualified name is looked up from the point where it appears, so
// N::x does not find the x declared in a later part of N
namespace N { int y = 1; }
int f() { return N::x; }
namespace N { int x = 2; }
int main() { return f(); }
